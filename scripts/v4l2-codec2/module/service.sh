#!/system/bin/sh
# Deploy the AOSP v4l2_codec2 stack on mainline Venus.
# The VINTF manifest fragment and seccomp policy shadow are mounted in
# post-fs-data.sh. This script refuses to start the store unless the seccomp
# base policy is readable, because a declared-but-failing store aborts
# system_server on every boot (P618-125 / P618-126).

MODDIR=${0%/*}
LOG=/data/local/tmp/pipa_v4l2_codec2.log
SVC=android.hardware.media.c2-service-v4l2
BIN=$MODDIR/files/bin/hw/$SVC
LIBDIR=$MODDIR/files/lib64
BASE=android.hardware.media.c2-default-seccomp_policy

log() { echo "$(date '+%F %T') [svc] $*" >> "$LOG"; }

while [ "$(getprop sys.boot_completed)" != "1" ]; do sleep 2; done
sleep 6

log "started domain=$(cat /proc/self/attr/current 2>/dev/null) uid=$(id -u)"

# Hard gate: the service aborts on a missing seccomp policy, and an aborting
# store that the VINTF manifest already declared takes system_server down with
# it. Never start in that state.
if [ ! -s "/vendor/etc/seccomp_policy/$BASE" ]; then
    log "seccomp policy $BASE missing - refusing to start"
    exit 0
fi

setprop debug.stagefright.c2-poolmask 0xfc0000
log "c2-poolmask=$(getprop debug.stagefright.c2-poolmask)"

# The codec list generator runs as the media user; without the vendor config
# label it cannot open the bind-mounted XML and every c2.v4l2 component is
# dropped from the codec list ("unable to open media codecs configuration xml
# file", BOOT_LOG 2026-12-21).
chcon u:object_r:vendor_configs_file:s0 "$MODDIR/files/media_codecs_c2_v4l2.xml" 2>/dev/null
mount -o bind "$MODDIR/files/media_codecs_c2_v4l2.xml" /vendor/etc/media_codecs_c2.xml \
    && log "codec xml mounted" || log "codec xml mount FAILED"

if [ -x "$BIN" ]; then
    if ! pgrep -f "$SVC" >/dev/null 2>&1; then
        # Preload the vendor allocator shim: V4L2PluginStore cannot dlopen it
        # by name in this deployment, and without it the store hands out
        # gralloc allocators for every id (breaking ION linear buffers).
        # LD_LIBRARY_PATH order matters: the swcodec apex ships an older
        # libstagefright_foundation that must not shadow /system/lib64
        # (P618-115).
        LD_PRELOAD=$LIBDIR/libv4l2_codec2_vendor_allocator.so \
        LD_LIBRARY_PATH=$LIBDIR:/system/lib64:/vendor/lib64:/apex/com.android.media.swcodec/lib64:/apex/com.android.i18n/lib64 \
            nohup setsid "$BIN" >> "$LOG" 2>&1 < /dev/null &
        log "started $SVC pid $!"
    else
        log "$SVC already running"
    fi
else
    log "binary missing, nothing started"
fi
