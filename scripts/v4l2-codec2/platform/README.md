# Building a patched `libcodec2_client.so` (self-hosted AOSP 17)

Why this exists: after the v4l2 store was working (P618-125/126) the picture was
still corrupted. Every buffer the compositor sees on this build is RGBA/AB24
(29 layers at `req fmt:1`, no YCbCr layer anywhere), while the decoder's capture
blocks are genuine NV12. `BufferQueueProducer` only falls back to
`mDefaultBufferFormat` when the caller passes format 0, so the explicit RGBA has
to be changed where the producer asks for a buffer — inside
`/system/lib64/libcodec2_client.so`, a platform library. See BOOT_LOG P618-127
and P618-128.

The store-only NDK build cannot produce this library: it needs soong and a full
Android 17 tree. Hence the self-hosted workflow.

## 1. Build host prerequisites

* Linux x86_64 with the Android 17 tree checked out, e.g.

      mkdir -p ~/aosp17 && cd ~/aosp17
      repo init -u https://android.googlesource.com/platform/manifest -b <android-17 tag>
      repo sync -j"$(nproc)"

* Tree must contain `build/envsetup.sh` and have been built once so `$OUT`
  exists (`source build/envsetup.sh && lunch <target> && m nothing`).
* Packages: `patch zip git openjdk-21-jdk python3 unzip bison flex libssl-dev`

`m libcodec2_client` only builds that one shared library, so an incremental tree
is enough; a full `m` is not required.

## 2. Install the runner

On the build host, as a dedicated user that can read the tree:

1. GitHub → repo → Settings → Actions → Runners → **New self-hosted runner** →
   Linux → follow the downloaded instructions
   (`./config.sh --url ... --token ...`).
2. Register it with the labels the workflow pins:

       ./config.sh --url https://github.com/arpittailang/pipa-kernel-6.18 \
                   --token <TOKEN> \
                   --labels self-hosted,linux,aosp17 \
                   --name aosp17-pipa \
                   --work _work

3. Install as a service so it survives reboots:

       sudo ./svc.sh install <user>
       sudo ./svc.sh start

4. Export the tree location for the runner service (systemd unit of `svc.sh`):

       AOSP_ROOT=/home/<user>/aosp17
       AOSP_LUNCH=aosp_pipa-userdebug

   Either add `Environment=` lines to the generated unit, or place them in the
   runner's `.env` via `./env.sh`:

       echo 'export AOSP_ROOT=/home/<user>/aosp17' >> .env
       echo 'export AOSP_LUNCH=aosp_pipa-userdebug' >> .env

The workflow fails fast with a clear message if `AOSP_ROOT` is unset or has no
`build/envsetup.sh`, so a misconfigured runner cannot produce a bogus artifact.

## 3. Run the build

Push to `v4l2-build`, or run it manually:

    Actions → "libcodec2_client build (self-hosted AOSP tree)" → Run workflow

Inputs:

| input | default | meaning |
|---|---|---|
| `lunch_target` | `aosp_pipa-userdebug` | lunch target inside the tree |
| `revert_patch` | `0` | set to `1` for a stock control build |

What the job does:

1. reverses any previously applied copy of the patch (idempotent re-runs), then
   applies `scripts/v4l2-codec2/platform/patches/*.patch` with `patch -p1`
2. `source build/envsetup.sh && lunch $AOSP_LUNCH && m libcodec2_client`
3. copies the resulting `libcodec2_client.so`, writes a `.sha256` sidecar and a
   `module.prop`, and zips a KernelSU overlay module
4. force-pushes only the products to the `codec2-client-output` branch

## 4. Install on the device

Fetch the artifact branch (no auth needed for a public repo):

    git fetch origin codec2-client-output
    git show FETCH_HEAD:SHA256SUMS

Install **only** through the KernelSU manager (Modules → Install from storage).

Do **not** adb-push the library into `/data/adb/modules/libcodec2client_yuv/system/`.
This device already uses `meta-overlayfs`, which copies each module's partition
directories into a ext4 image (`/data/adb/modules/meta-overlayfs/modules.img`) at
install time and mounts it as
`lowerdir=/data/adb/modules/meta-overlayfs/mnt/<module>/system:/system`.
Files adb-pushed afterwards never enter that image, so the overlay silently
ignores them and the module appears to "do nothing":

    # verified on device (P618-131)
    lowerdir=/data/adb/modules/meta-overlayfs/mnt/pipa_pen_keyboard_hyperos_fix/system:/system

The manager-driven install is what puts the library into the image. The module's
`post-fs-data.sh` additionally re-checks the sha256 sidecar, relabels the copy and
bind-mounts it over `/system/lib64/libcodec2_client.so`, which covers setups where
the overlay is not active. It refuses to mount anything that does not match the
sidecar — a truncated library must never shadow a system one.

### Why this module can bootloop, and how to recover

`/system/lib64/libcodec2_client.so` is mapped by 106 processes on this build,
**including `system_server`**. The overlay replaces it at boot, before any module
script runs, so:

* the sha256 guard in `post-fs-data.sh` does **not** protect the overlay path
* an ABI-incompatible or crashing build takes `system_server` down and loops —
  the same failure class as P618-125

Recovery, in order:

1. KernelSU safe mode (hold **volume-down** while booting) disables all modules.
2. From a shell with root:
   `touch /data/adb/modules/libcodec2client_yuv/disable` then reboot.
3. If the device still loops, add `skip_mount` inside the module directory so the
   content is left under `/data/adb/modules` instead of the image:
   `touch /data/adb/modules/libcodec2client_yuv/skip_mount`
4. Last resort: restore the stock library from the OTA image or a previous
   `libcodec2_client.so` backup taken before the first install.

**Before the first install, save the stock library:**

    adb shell su -c 'cp /system/lib64/libcodec2_client.so /sdcard/stock_libcodec2_client.so'

That single file is what makes the risky step reversible.

## 5. Verify

    adb shell su -c 'cat /data/local/tmp/libcodec2client_yuv.log'

`[pfd] RESULT` / `[svc] RESULT: patched library is in place` means the swap took.
Then play a clip and re-check the layer:

    adb shell dumpsys SurfaceFlinger | grep -A1 'BLAST Consumer.*miui.video' | head -4

Success looks like `req fmt:35` / a YCbCr plane instead of `req fmt:1` with an
`R/G/B/A ... stride:7680` plane.

## 6. Rollback

Two independent ways, both safe:

* runtime: `adb shell su -c 'setprop persist.pipa.codec2.surface_format 0'` and
  restart playback — the patch becomes a no-op
* permanent: `adb shell su -c 'touch /data/adb/modules/libcodec2client_yuv/remove'`
  and reboot; the stock library is used again

If the device will not boot, boot to a shell and
`touch /data/adb/modules/libcodec2client_yuv/disable`.

## 7. Troubleshooting

| symptom | cause |
|---|---|
| `AOSP_ROOT is not set` | runner env missing; see step 2.4 |
| `no build/envsetup.sh under ...` | wrong path, or tree not synced |
| patch applies with fuzz / rejects | tree already carries a different change to `LegacyGraphicsTracker.cpp`; `git -C <tree>/frameworks/av diff` first |
| `libcodec2_client.so not found under $OUT` | `lunch` target mismatch, or the tree was never built |
| layer still `req fmt:1` after reboot | bind mount refused (check the log for `hash mismatch`), or the app holds an old surface — force-stop and reopen |
| video gone entirely | rollback with `persist.pipa.codec2.surface_format=0`, then `disable` the module |
