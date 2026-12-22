#!/system/bin/sh
# Post-boot verification for the patched libcodec2_client.so.
#
# post-fs-data.sh does the mounting; this script reports whether the running
# system actually picked it up, so a failed overlay shows up as a log line
# instead of as silently corrupted video.

MODDIR=${0%/*}
LOG=/data/local/tmp/libcodec2client_yuv.log
SRC="$MODDIR/system/lib64/libcodec2_client.so"
DST="/system/lib64/libcodec2_client.so"
SHAFILE="$MODDIR/files/libcodec2_client.so.sha256"

log() { echo "$(date '+%F %T') [svc] $*" >> "$LOG"; }

while [ "$(getprop sys.boot_completed)" != "1" ]; do sleep 2; done
sleep 5

log "boot completed, verifying libcodec2_client"

want="unknown"
[ -s "$SHAFILE" ] && want=$(cut -d' ' -f1 < "$SHAFILE")

dst_got=$(sha256sum "$DST" 2>/dev/null | cut -d' ' -f1)
src_got=$(sha256sum "$SRC" 2>/dev/null | cut -d' ' -f1)

log "expected=$want"
log "on-disk /system/lib64=$dst_got"
log "module copy=$src_got"

if [ -n "$want" ] && [ "$dst_got" = "$want" ]; then
    log "RESULT: patched library is in place"
else
    log "RESULT: stock library still in place - overlay/bind did not take effect"
fi

# Whether the media stack mapped the patched file. Only informational: the
# mapping happens when the first codec is created, so an empty result just means
# nothing has played yet.
mapped=$(grep -l 'libcodec2_client.so' /proc/*/maps 2>/dev/null | wc -l)
log "processes with libcodec2_client mapped: $mapped"

log "toggle persist.pipa.codec2.surface_format=$(getprop persist.pipa.codec2.surface_format)"
