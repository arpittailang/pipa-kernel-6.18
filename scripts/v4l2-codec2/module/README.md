# pipa_v4l2_codec2 kernel-module scripts

These are the on-device scripts for the `pipa_v4l2_codec2` KernelSU module that
deploys the AOSP `v4l2_codec2` store on mainline Venus. They are kept here so a
device reinstall is reproducible instead of living only on one tablet.

## Why the ordering matters

`post-fs-data.sh` must NOT declare the codec2 store before the seccomp policy is
usable. If the VINTF fragment declares `aidl IComponentStore/default` while the
service then aborts on a missing
`/vendor/etc/seccomp_policy/android.hardware.media.c2-default-seccomp_policy`,
`system_server` fails `Codec2Client::CreateFromService("default")` and aborts the
whole process, which restarts and repeats forever (bootloop, P618-125).

Order enforced by `post-fs-data.sh`:

1. build the seccomp policy shadow
2. verify the base policy is readable and non-empty through `/vendor`
3. only then bind the VINTF fragment
4. set `media.c2.hal.selection=aidl` only when the bind is really in `/proc/mounts`

Any gate failure logs and exits without declaring the store, so the device boots
with the stock (QTI) store instead of looping.

`service.sh` re-checks the policy and refuses to start the store without it, then
mounts the codec XML and starts the binary in the **ksu domain**. Do not start
this service with `runcon u:r:su:s0`: a codec2 HAL in the su domain is not
reachable from `system_server`, which turns a decoder failure into a bootloop.

## Required module files

    files/seccomp/android.hardware.media.c2-default-seccomp_policy
    files/seccomp/android.hardware.media.c2-extended-seccomp_policy
    files/c2_manifest_vendor.xml            # declares aidl IComponentStore/default
    files/media_codecs_c2_v4l2.xml          # c2.v4l2.* component declarations
    files/bin/hw/android.hardware.media.c2-service-v4l2
    files/lib64/libc2plugin_store.so
    files/lib64/libv4l2_codec2_vendor_allocator.so

All bind-mounted files need `u:object_r:vendor_configs_file:s0`; without the
label the codec list generator (running as the media user) cannot open the XML
and every `c2.v4l2.*` entry is dropped.

## Install

    cp post-fs-data.sh service.sh /data/adb/modules/pipa_v4l2_codec2/
    chmod 755 /data/adb/modules/pipa_v4l2_codec2/*.sh
    touch /data/adb/modules/pipa_v4l2_codec2/update    # re-run on next boot

Always keep `*.bak` copies of the previous working scripts on the device so a
regression can be reverted without pulling files.

## Known issue after this point

Decode works (`c2.v4l2.avc/hevc/vp8/vp9`, NV12 capture blocks), but the display
layer is allocated AB24/RGBA by the platform codec2 client
(`/system/lib64/libcodec2_client.so`), so playback shows sheared, wrongly
coloured output. `BufferQueueProducer::dequeueBuffer` only applies
`mDefaultBufferFormat` when the caller passes format 0, and the client passes an
explicit RGBA, so no runtime property can override it. See BOOT_LOG P618-124 and
P618-127.
