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
    # The header and source revisions must match (device ABI): never fall
    # back to another branch silently.
    if ! git clone --depth 1 -b "$BRANCH" "$GERRIT/$repo" "$dir"; then
        echo "ERROR: cannot clone $repo at '$BRANCH'" >&2
        exit 1
    fi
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
clone_repo external/libcxx
clone_repo external/libcxxabi

echo "AOSP sources in $DEST"
