#!/usr/bin/env bash
# Cross-build libc2plugin_store.so for arm64 Android from AOSP v4l2_codec2.
# Usage: build.sh <aosp-headers-dir> <out-dir> <ndk-dir> <api-level>
# First draft (P618-101): expect missing includes on the first CI runs; see
# docs/VIDEO_HW_DECODE_RESEARCH.md section 7.
set -euo pipefail

AOSP="${1:?aosp dir}"
OUT="${2:?out dir}"
NDK="${3:?ndk dir}"
API="${4:-36}"
SRC="$OUT/v4l2_codec2"
mkdir -p "$OUT"

if [ ! -d "$SRC/.git" ]; then
    git clone --depth 1 https://android.googlesource.com/platform/external/v4l2_codec2 "$SRC"
fi

TOOLCHAIN="$NDK/toolchains/llvm/prebuilt/linux-x86_64"
CXX="$TOOLCHAIN/bin/clang++"

# AOSP includes HIDL headers as <android/hardware/...>. The source trees keep
# them as hardware/.../interfaces, so build a small shim tree for the compiler.
SHIM="$OUT/shim"
mkdir -p "$SHIM/android/hardware/graphics/common" \
         "$SHIM/android/hardware/graphics/bufferqueue" \
         "$SHIM/android/hardware/media/c2" "$SHIM/gtest"
ln -sfn "$AOSP/interfaces/graphics/common/1.0" \
        "$SHIM/android/hardware/graphics/common/1.0"
ln -sfn "$AOSP/interfaces/graphics/bufferqueue/2.0" \
        "$SHIM/android/hardware/graphics/bufferqueue/2.0"
ln -sfn "$AOSP/interfaces/media/c2/1.0" "$SHIM/android/hardware/media/c2/1.0"
ln -sfn "$AOSP/interfaces/media/c2/1.2" "$SHIM/android/hardware/media/c2/1.2"
# libchrome's gtest_prod_util.h only needs the FRIEND_TEST macro.
printf '#pragma once\n#define FRIEND_TEST(tc, tn) friend class tc##_##tn##_Test\n' \
    > "$SHIM/gtest/gtest_prod.h"

INCLUDES=(
    -I"$SHIM"
    -I"$SRC/plugin_store/include"
    -I"$SRC/v4l2/include"
    -I"$SRC/components/include"
    -I"$SRC/common/include"
    -I"$AOSP/av/media/codec2/core/include"
    -I"$AOSP/av/media/codec2/vndk/include"
    -I"$AOSP/av/media/codec2/sdl/include"
    -I"$AOSP/av/media/codec2/sfplugin/include"
    -I"$AOSP/av/media/codec2/hidl/1.0/utils/include"
    -I"$AOSP/av/media/codec2/hidl/1.2/utils/include"
    -I"$AOSP/av/media/libstagefright"
    -I"$AOSP/av/media/libstagefright/foundation/include"
    -I"$AOSP/core/libutils/include"
    -I"$AOSP/core/libcutils/include"
    -I"$AOSP/core/libsystem/include"
    -I"$AOSP/logging/liblog/include"
    -I"$AOSP/native/libs/ui/include"
    -I"$AOSP/native/libs/nativewindow/include"
    -I"$AOSP/native/libs/arect/include"
    -I"$AOSP/libhardware/include"
    -I"$AOSP/libchrome"
    -I"$AOSP/libyuv/include"
    -I"$AOSP/minijail"
)

SRCS=(
    "$SRC"/plugin_store/*.cpp
    "$SRC"/common/*.cpp
    "$SRC"/v4l2/*.cpp
    "$SRC"/components/*.cpp
)

# No libc++ in DT_NEEDED: the store is a plugin loaded by the codec2 service,
# which already has the platform libc++.so. Undefined symbols are allowed in
# a shared library and resolve from the host process at load time.
"$CXX" --target="aarch64-linux-android$API" \
    -std=c++17 -O2 -fPIC -shared -nostdlib++ \
    -Wno-unused-parameter -Wno-deprecated-declarations \
    "${INCLUDES[@]}" "${SRCS[@]}" \
    -llog -o "$OUT/libc2plugin_store.so"

echo "built $OUT/libc2plugin_store.so"
