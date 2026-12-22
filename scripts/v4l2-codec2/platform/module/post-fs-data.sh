#!/system/bin/sh
# Belt-and-braces loader for the patched libcodec2_client.so.
#
# The KernelSU module already ships the library under system/lib64/, so the
# overlay normally replaces it at boot. This script additionally bind-mounts the
# module copy over /system/lib64/libcodec2_client.so, so the replacement still
# happens on devices where the overlay is not active, and so a bad copy can be
# detected and refused instead of silently half-replacing a system library.
#
# Safety rules:
#   - never mount an empty or truncated file
#   - verify the copy against the build-time sha256 before touching /system
#   - if anything fails, log and exit 0 so the stock library stays in place
#     (a broken /system/lib64/libcodec2_client.so would break all media playback)

MODDIR=${0%/*}
LOG=/data/local/tmp/libcodec2client_yuv.log
SRC="$MODDIR/system/lib64/libcodec2_client.so"
DST="/system/lib64/libcodec2_client.so"
SHAFILE="$MODDIR/files/libcodec2_client.so.sha256"

log() { echo "$(date '+%F %T') [pfd] $*" >> "$LOG"; }

mkdir -p "$(dirname "$LOG")" 2>/dev/null
log "start domain=$(cat /proc/self/attr/current 2>/dev/null) uid=$(id -u)"

if [ ! -s "$SRC" ]; then
    log "module library missing or empty: $SRC - leaving stock library"
    exit 0
fi

# Reject a bad copy before it can reach /system.
if [ -s "$SHAFILE" ]; then
    want=$(cut -d' ' -f1 < "$SHAFILE")
    got=$(sha256sum "$SRC" | cut -d' ' -f1)
    if [ "$want" != "$got" ]; then
        log "hash mismatch, refusing to mount: want=$want got=$got"
        exit 0
    fi
    log "module library verified ($got)"
else
    log "no sha256 sidecar, proceeding without hash check"
fi

# Match the stock label/permissions: a system library must not keep a
# data-file context, or the dynamic linker refuses to map it for app processes.
chown root:root "$SRC" 2>/dev/null
chmod 644 "$SRC" 2>/dev/null
chcon u:object_r:system_lib_file:s0 "$SRC" 2>/dev/null \
    || log "warning: chcon on module copy failed"

if [ ! -f "$DST" ]; then
    log "target $DST missing - nothing to replace"
    exit 0
fi

# Already live? Same inode means the overlay or an earlier bind did the job.
src_inode=$(stat -c %i "$SRC" 2>/dev/null)
dst_inode=$(stat -c %i "$DST" 2>/dev/null)
if [ -n "$src_inode" ] && [ "$src_inode" = "$dst_inode" ]; then
    log "already active (inode $src_inode), no mount needed"
    exit 0
fi

mount -o bind "$SRC" "$DST" \
    && log "bind mounted over $DST" \
    || log "bind mount FAILED - relying on overlay"

# Report what is actually visible now, so a boot log tells the truth.
if [ "$(sha256sum "$DST" 2>/dev/null | cut -d' ' -f1)" = "$(sha256sum "$SRC" | cut -d' ' -f1)" ]; then
    log "post-mount verification OK"
else
    log "post-mount verification MISMATCH - stock library still visible"
fi

log "toggle persist.pipa.codec2.surface_format=$(getprop persist.pipa.codec2.surface_format)"
