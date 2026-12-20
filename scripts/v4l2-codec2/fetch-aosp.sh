#!/usr/bin/env bash
# Sparse-clone the AOSP header sources needed to cross-build v4l2_codec2.
# Usage: fetch-aosp.sh <branch-or-tag> <dest-dir>
# First draft (P618-101): the dir list is best effort and will grow as the
# compiler reports missing headers.
set -euo pipefail

BRANCH="${1:?branch}"
DEST="${2:?dest}"
GERRIT="https://android.googlesource.com/platform"
mkdir -p "$DEST"

clone_sub() {
    local repo="$1"; shift
    local dir="$DEST/$(basename "$repo")"
    if [ ! -d "$dir/.git" ]; then
        git clone --depth 1 --filter=blob:none --sparse -b "$BRANCH" \
            "$GERRIT/$repo" "$dir"
    fi
    git -C "$dir" sparse-checkout set "$@"
}

clone_sub frameworks/av \
    media/codec2 media/libstagefright/foundation media/libstagefright/bufferpool
clone_sub system/core libcutils libutils libsystem
clone_sub system/logging liblog
clone_sub frameworks/native libs/ui libs/nativewindow libs/arect
clone_sub hardware/interfaces \
    graphics/common/1.0 graphics/bufferqueue/2.0 media/c2/1.0 media/c2/1.2
clone_sub hardware/libhardware include
clone_sub external/libchrome base
clone_sub external/libyuv files/include
clone_sub external/minijail

echo "AOSP headers in $DEST"
