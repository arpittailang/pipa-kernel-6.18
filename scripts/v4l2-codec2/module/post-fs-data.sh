#!/system/bin/sh
# Early mounts, ordered so a broken policy can never declare a store that then
# fails to start. That combination aborted system_server on every boot
# ("Check failed: mClient Failed to create Codec2Client to service \"default\"")
# because the VINTF fragment declared the AIDL store while the service died on
# the missing seccomp policy file (P618-125 / P618-126).
#
# Order:
#   1. build the seccomp policy shadow
#   2. verify the policy is readable and non-empty through /vendor
#   3. only then bind the VINTF fragment (declares aidl IComponentStore/default)
#   4. only then select the AIDL store
MODDIR=${0%/*}
LOG=/data/local/tmp/pipa_v4l2_codec2.log
log() { echo "$(date '+%F %T') $*" >> "$LOG"; }

VENDOR_CTX=u:object_r:vendor_configs_file:s0
BASE=android.hardware.media.c2-default-seccomp_policy
SHADOW=/data/local/tmp/seccomp_shadow
MANIFEST=/vendor/etc/vintf/manifest/c2_manifest_vendor.xml

log "[pfd] started domain=$(cat /proc/self/attr/current 2>/dev/null) uid=$(id -u)"

# --- 1. seccomp policy shadow first ---
rm -rf "$SHADOW"
mkdir -p "$SHADOW"
cp /vendor/etc/seccomp_policy/* "$SHADOW"/ 2>/dev/null
cp "$MODDIR/files/seccomp/android.hardware.media.c2-default-seccomp_policy" "$SHADOW"/ 2>/dev/null
cp "$MODDIR/files/seccomp/android.hardware.media.c2-extended-seccomp_policy" "$SHADOW"/ 2>/dev/null
chmod 644 "$SHADOW"/* 2>/dev/null
chcon "$VENDOR_CTX" "$SHADOW" "$SHADOW"/* 2>/dev/null

if [ ! -s "$SHADOW/$BASE" ]; then
    log "[pfd] seccomp policy MISSING in shadow - NOT declaring the store"
    exit 0
fi

mount -o bind "$SHADOW" /vendor/etc/seccomp_policy \
    && log "[pfd] seccomp shadow mounted" || log "[pfd] seccomp mount FAILED"

# --- 2. verify what the service will actually read ---
if [ ! -s "/vendor/etc/seccomp_policy/$BASE" ]; then
    log "[pfd] seccomp policy unreadable after mount - NOT declaring the store"
    exit 0
fi
log "[pfd] seccomp policy verified ($(wc -c < "/vendor/etc/seccomp_policy/$BASE") bytes)"

# --- 3. VINTF fragment (only with a usable policy) ---
chcon "$VENDOR_CTX" "$MODDIR/files/c2_manifest_vendor.xml" 2>/dev/null
mount -o bind "$MODDIR/files/c2_manifest_vendor.xml" "$MANIFEST" \
    && log "[pfd] manifest mounted" || log "[pfd] manifest mount FAILED"

# --- 4. select the AIDL store only when the fragment is really bound ---
if grep -q 'c2_manifest_vendor.xml' /proc/mounts; then
    setprop media.c2.hal.selection aidl
    log "[pfd] media.c2.hal.selection=$(getprop media.c2.hal.selection)"
else
    log "[pfd] manifest not bound - leaving hal.selection unset (stock HIDL store)"
fi
