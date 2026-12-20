#!/usr/bin/env bash
# Shallow-clone the AOSP sources needed to cross-build v4l2_codec2.
# Usage: fetch-aosp.sh <branch-or-tag> <dest-dir>
# First draft (P618-101): the repo list is best effort and will grow as the
# compiler reports missing headers.
set -euo pipefail

BRANCH="${1:?branch}"
DEST="${2:?dest}"
GERRIT="https://android.googlesource.com/platform"
mkdir -p "$DEST"

clone_repo() {
    local repo="$1"
    local dir="$DEST/$(basename "$repo")"
    if [ -d "$dir/.git" ]; then
        return
    fi
    # Fall back to the default branch when the requested one does not exist.
    git clone --depth 1 -b "$BRANCH" "$GERRIT/$repo" "$dir" 2>/dev/null || \
        git clone --depth 1 "$GERRIT/$repo" "$dir"
}

clone_repo frameworks/av
clone_repo frameworks/native
clone_repo system/core
clone_repo system/logging
clone_repo system/libbase
clone_repo system/libhidl
clone_repo system/libhwbinder
clone_repo system/libfmq
clone_repo system/tools/hidl
clone_repo hardware/interfaces
clone_repo hardware/libhardware
clone_repo external/libchrome
clone_repo external/libyuv
clone_repo external/jsoncpp
clone_repo external/fmtlib
clone_repo external/minijail

# aidl compiler for the stable AIDL headers (see build.sh). The SDK
# build-tools package ships a prebuilt aidl; r35 extracts as android-15.
SDK_BT="$DEST/../build-tools"
if [ ! -x "$SDK_BT/android-15/aidl" ]; then
    mkdir -p "$SDK_BT"
    curl -fsSL -o "$SDK_BT/build-tools.zip" \
        https://dl.google.com/android/repository/build-tools_r35_linux.zip
    unzip -q -o "$SDK_BT/build-tools.zip" -d "$SDK_BT"
    rm -f "$SDK_BT/build-tools.zip"
fi

echo "AOSP sources in $DEST"
