# pipa 6.18 BOOT_LOG

Chronological record of the 6.18 bring-up on the Xiaomi Pad 6 (pipa, SM8250),
continuing arpittailang/pipa-kernel-6.18 = fork of
mengguizzz/pipa-mainline-ack6.18 (branch android17-6.18-lts).
Device serial fdf27f27, slot B. No rollbacks on this goal: every failure is
investigated, evidenced and fixed.

## P618-001 (first 6.18 boot: menguizzz boot.img)

- boot.img (SHA-256 9F8090C178B0ABA20617939927BF4BE4623D9F7019BE8614E16A967CBB643F10)
  flashed to boot_b: header v3, gzip kernel 23,340,476 B -> Image 73,525,760 B,
  "Linux version 6.18.68-android16-6-g3a452cfdd7ca-Elaina-4k #38 SMP PREEMPT".
- RESULT: boots to Android, sys.boot_completed=1, adb works.
- DISPLAY: black. Evidence: screencap 1024x768 all-black; SurfaceFlinger
  activeMode=1024x768 dummy; /dev/dri only card1; DRM connector card1-DSI-1
  connected [1800x2880].

## P618-002 (display root cause: simpledrm owns card0)

- dmesg: `[0.314] [drm] Initialized simpledrm 1.0.0 for 9c000000.framebuffer on minor 0`
  then `[0.830] [drm] Initialized msm_drm 1.13.0 for ae01000.display-controller on minor 1`.
- msm_drm registers fine and its fb is 1800x2880 (`pipa-fb: surface=1800x2880`),
  panel prepare/enable succeed (PPS, DSC, `panel enable end ret=0`, 120 Hz scan sync).
- drm_hwcomposer (the vendor composer) opens card0 = simpledrm -> dummy
  1024x768@60 display; msm_drm on card1 is never used.
- FIX: disable the simple-framebuffer node in sm8250-xiaomi-pipa.dts and
  CONFIG_DRM_SIMPLEDRM in pipa_defconfig (the 6.12 project applied the same
  config fix for the same reason). Needs a CI build + boot to verify.

## P618-003 (touch/panel DSI read failures at boot)

- dmesg at boot: `msm_dsi_host_cmd_rx:Invalid response cmd buf=00 00 00 00`,
  `pipa-panel-status: after-display-on power=0x00 ret=-61`, `could not read
  lockdown info`, then `drm_panel.c: panel_prepared failed: -11`.
- The -11 is the TOUCH FOLLOWER (nt36xxx panel_prepared -> -EAGAIN because the
  display-maker read failed), not the panel itself: at t=154 s the same reads
  succeed (`power=0x9e signal=0x80`) and the panel fully enables. Open item:
  why DSI reads return ENODATA early after boot.
- Also found: MIUI's abnormal-killer treats a composer/SF exit as a stability
  event ("MIUI reboot for Abnormal Killer Exit Process
  vendor.qti.hardware.display.composer") - do not pkill display HALs.

## P618-004 (CI run 1 failed: bindgen too old)

- build.log (ci-output c110675): `error: unexpected argument '--with-attribute-custom-enum' found` at rust/Makefile:377 -> bindgen-cli 0.69.4 lacks the flag (added in bindgen 0.71.0 per upstream changelog).
- FIX: workflow installs bindgen-cli 0.72.0 and rustfmt for 1.83.0. Verified fixed: run 2 reached BINDGEN successfully.

## P618-005 (CI run 2 failed: EXTRA_FIRMWARE_DIR outside the tree)

- build.log (ci-output d1c823c): `make[6]: *** No rule to make target '../firmware-pipa/novatek/nt36532_csot.bin', needed by 'drivers/base/firmware_loader/builtin/novatek/nt36532_csot.bin.gen.o'` - the defconfig embeds novatek touch + ath11k + regulatory firmware from a directory outside the repo, absent on CI runners.
- FIX: vendored the 7 files into `firmware-pipa/` in the repo and set `CONFIG_EXTRA_FIRMWARE_DIR="firmware-pipa"`.

## P618-004 (CI run 1 failed: bindgen too old)

- build.log (ci-output c110675): `error: unexpected argument '--with-attribute-custom-enum' found` at rust/Makefile:377 -> bindgen-cli 0.69.4 lacks the flag (added in bindgen 0.71.0 per upstream changelog).
- FIX: workflow installs bindgen-cli 0.72.0 and rustfmt for 1.83.0.

## P618-006 (KGSL CP hang on 6.18 + fastboot drop explained)

- dmesg (this boot): `kgsl kgsl-3d0: CP | Protected mode error | WRITE | addr=50e | status=60050e`,
  `MISC: GPU hang detected`, `ndroid.systemui: gpu fault ctx 5 ctx_type GL ts 4160 status 00800005`,
  `adreno-a6xx-gmu: Suspended GMU` - the same CP-protect 0x50e defect fixed on 6.12
  (patch 0004). FIX: ported the same predicate to 555a3a8b8 (a6xx_perfctr_sram_init_blocked,
  guards in adreno_a6xx_ringbuffer.c and adreno_a6xx_preempt.c).
- The earlier fastboot drop was NOT a spontaneous kernel crash: pstore console
  (ps_618_prev) shows the framework's abnormal-killer reboot after the composer
  pkill, and cmdline sets reboot=panic_warm -> bootloader target.
- ADSP does not come up on 6.18: `remoteproc2: Direct firmware load for adsp.mdt
  failed with error -2` (same for cdsp, slpi) then `wait for /sys/kernel/boot_adsp/boot
  timed out`. /vendor/firmware does not carry adsp.mdt. This blocks sensors,
  Dolby/audio effects. Next fix: carry the firmware in the boot ramdisk
  (/lib/firmware) like the 6.12 project did, or place it in the vendor image.

## P618-007 (DSP firmware secured for the ramdisk)

- Root probe read /vendor/firmware_mnt/image (vfat sde30, shell-denied): adsp.b00-b18+mdt (19.1 MB),
  cdsp.b00-b11+mdt (5.5 MB), slpi.b00-b20+mdt (7 MB). Copied to /data/local/tmp/dspfw via the probe,
  tared (15,268,379 B, SHA-256 d7b8a8d9665aaffb205457f63be7365d2296f2567dcea70ae9d5a6fc6771df25),
  pulled and extracted to firmware-pipa/dsp/ on the PC.
- tools/pipa/mk-fw-cpio.py generates a chained newc cpio with lib/firmware/ entries (validated:
  54 entries, trailer ok) to append to the boot ramdisk at the next flash - the kernel unpacks
  concatenated initramfs archives, so adsp.mdt etc. become visible to remoteproc.

## P618-008 (CI run failed at BTF generation)

- build.log (ci-output c852350 for b9c237c): `Reached the limit of per-CPU variables: 4096` then
  `FAILED: load BTF from .tmp_vmlinux1.BTF.1: No such file or directory` / `Failed to generate BTF
  for vmlinux` - Ubuntu 24.04 pahole (dwarves 1.25) cannot encode this kernel's BTF. The tree does
  not pin a pahole minimum.
- FIX: CONFIG_DEBUG_INFO_BTF and DEBUG_INFO_BTF_MODULES disabled for bring-up (reversible; BTF is
  only needed for BPF CO-RE tooling, not for boot or vendor modules). Re-enable once a newer
  dwarves/pahole is available on the runner.

## P618-009 (CI: modules staging failed; release string had a dirty "+")

- Run 50126030795 (3014d82f2): steps 1-5 succeeded (Image, dtbs and all modules built). Step 6 failed:
  `FileNotFoundError: .../6.18.68-...-Elaina-4k+/6lowpan.ko` - the staging python flattened modules to
  basenames while modules.dep paths have subdirectories (same class of bug as 6.12 ATT171).
- Also observed: the release gained a "+" suffix (setlocalversion dirty marker), which would not match
  the flashed kernel's vermagic `...-Elaina-4k` and would block vendor modules from loading.
- FIX: staging python keeps the modules.dep relative path when copying; all build steps export
  LOCALVERSION= so setlocalversion does not append "+".

## P618-010 (CI Image booted: display VERIFIED 1800x2880, KGSL VERIFIED clean)

- CI run for d3625baf8 succeeded (ci-output 7ba5cca, release `...Elaina-4k` without the dirty +).
  112/114 SHA256SUMS verified; pipa.config and modules.load differ only by CRLF checkout
  (LF-normalized hashes match).
- Flashed boot_b = pipa618 boot.img (menguizzz ramdisk + DSP firmware cpio) with the CI Image
  (kernel inside byte-identical to ci-out/Image). Boots in ~35 s to boot_completed=1.
- DISPLAY (VERIFIED): /dev/dri/card0 is now msm_drm (simpledrm disabled), SurfaceFlinger
  activeMode=1800x2880 @120 Hz (was the 1024x768 dummy), screencap 1800x2880 with real content
  (avg R38 G37 B43 after wake).
- KGSL (VERIFIED): dmesg has 0 "CP | Protected mode error", 0 "GPU hang detected", 0 "gpu fault"
  (was 32/32/46-class on the earlier 6.18 boot).
- ADSP still fails: `adsp.mdt failed with error -2`. Root cause of the ramdisk embed not
  working: after Android pivot_root there is no /lib at all (probe: ls /lib -> No such file),
  so initramfs firmware is gone before remoteproc starts. Next fix: point
  firmware_class.path at /vendor/firmware_mnt/image (already holds adsp/cdsp/slpi) via the
  boot cmdline, or place the firmware in the vendor image.
- Still open: boot-time DSI reads return ENODATA (panel status/maker), touch probe retries until
  the panel re-enables (~154 s).

## P618-011 (ADSP booted; firmware must live in /vendor/firmware; sensors blocked on adsprpc ABI)

- Boot cmdline experiment: appending firmware_class.path=/vendor/firmware_mnt/image to boot.img
  works (last cmdline entry wins, verified in /sys/module/firmware_class/parameters/path), but the
  adsp request happens at t=0.72 s (kernel auto-boot) before any filesystem mount, and a later
  manual echo start > /sys/class/remoteproc/remoteproc2/state still fails:
  `loading /vendor/firmware_mnt/image/adsp.mdt failed with error -13` - the vfat files
  (r--r----- system:system) are not readable by the firmware loader context.
- /data/local/tmp/dspfw as fw path: also -13 (shell_data_file label).
- Overlay test (runtime, reversible): overlayfs on /vendor/firmware with upperdir in /data,
  files chmod 644 + chcon firmware_file -> echo start > state => `Booting fw image adsp.mdt,
  size 8220`, `remote processor adsp is now up`, state=running. PROVEN: firmware in
  /vendor/firmware with firmware_file label is the working configuration.
- Sensor stack still blocked: sscrpcd cannot open the downstream adsprpc device node
  (`open_device_node failed ... No such file or directory`, then `sscrpcd daemon will restart
  after 25ms`). /dev has fastrpc-adsp (mainline) only. Same downstream-ABI blocker as 6.12
  (ATT156-158): needs the downstream adsprpc driver port or a shim.
- PERMANENT FIX for DSP firmware: vendor image edit (copy adsp/cdsp/slpi into /vendor/firmware
  with firmware_file label, rebuild erofs, flash vendor_b) - not yet done; the runtime overlay
  works for this session only.

## P618-012 (venus up on 6.18; vendor modules are 6.12-era; ADSP overlay)

- /vendor/lib/modules are 6.12 modules: vermagic `6.12.119-android16-6-g3a452cfdd7ca-ab2026120101-4k`
  (proof: grep -a vermagic venus-core.ko). They can never load on 6.18 (insmod: Exec format error).
- CI 6.18 modules (vermagic `6.18.68-...-Elaina-4k SMP preempt mod_unload modversions aarch64`)
  load fine via insmod: venus_core, venus_dec, venus_enc, videocc_sm8250 -> /dev/video0 and
  /dev/video1 exist (venus decoder/encoder). camera.ko is not part of this tree's module set
  (external repo on 6.12); camera provider still SIGABRTs (userspace sensor layer).
- ADSP runtime overlay (P618-011) is active this session; audioserver runs but spams
  `Could not find android.hardware.audio.core.IModule/default in the VINTF manifest`.
- Permanent fixes queued: DSP firmware into the vendor image, 6.18 modules into
  /vendor/lib/modules (vendor image edit), then reboot-persistent verification.

## P618-013 (composer/text-jerking VALIDATED; GPU firmware path corrected)

- Evidence trail: SF was aborting with `no suitable EGLConfig found` (SkiaGLRenderEngine::chooseEglConfig) while KGSL retried every 5 s:
  `loading /vendor/firmware_mnt/image/a650_sqe.fw failed with error -13` / `request_firmware(a650_sqe.fw) failed: -2`.
  The firmware path experiments (P618-011) had overridden firmware_class.path away from /vendor/firmware, which already
  carries a650_sqe.fw; without SQE firmware the GPU init never completes, EGL exposes no configs, SF aborts -> flicker/scrambling.
- FIX: reflashed boot_b with the plain CI boot image (no cmdline override). Clean boot VERIFIED:
  boot_completed=1, surfaceflinger started once (no crash-loop; crash buffer empty for it), activeMode=1800x2880.
- KGSL steady state after fix: pipa-pt-executed shows hw == expected and idle=0 (TTBR0 synced), 0 gpu faults,
  0 GPU hangs, 0 CP protected-mode errors.
- Runtime ADSP overlay still required for DSP firmware (adsp.mdt is NOT in /vendor/firmware) until the vendor image edit lands.

## P618-014 (adsprpc compat node live; sscrpcd reaches static-PD, EPERM from the init-handle guard)

- Build 95d82085c flashed: /dev/adsprpc-smd and -secure exist once ADSP is running
  (label u:object_r:vendor_qdsp_device:s0). sscrpcd opens the node and gets
  "Successfully opened handle 0x0 for createstaticpd:sensorspd" but apps_dev_init fails EPERM.
- No SELinux AVC denial for sscrpcd (probe). The EPERM is fastrpc.c:1272: user-mode invoke of
  FASTRPC_INIT_HANDLE (1) is refused. The downstream driver allows handle-1 invokes from its
  secure node (D:2546-2551); the compat path now mirrors that trusted-vendor semantics by
  invoking handle 1 in kernel mode.

## P618-015 (Phase 0 re-established on the HEAD build; P618-014 still fails on device; ledger)

- Stack identity (VERIFIED, device fdf27f27, slot _b, boot_completed=1, Enforcing): the running
  kernel IS the HEAD build - boot_b kernel Image SHA-256 765248520b2d... equals ci-out/Image equals
  the published ci-output 9e60638 blob ("ci output for 44ddead99"), and the running /proc/config.gz
  equals ci-out/pipa.config (0 differences). Release 6.18.68-android16-6-g3a452cfdd7ca-Elaina-4k,
  built 2026-12-17 21:28:43 UTC. So P618-014's change (44ddead99) is in the running kernel.
- vendor_b = v6 image (SHA-256 bf83cb22..., 621293568 B, exact). Boot ramdisk = menguizzz 992-entry
  ramdisk, no firmware. vendor_boot_b head SHA-256 9D8B9E2A... (header v3, vendor_ramdisk_size 0,
  dtb_size 0, cmdline carries firmware_class.path=/vendor/firmware); no local artifact matches it.
- P618-014 validation on device: FAIL - sscrpcd still logs, every ~1 s,
  `remote_handle_open: Successfully opened handle 0x0 for ...createstaticpd:sensorspd` then
  `apps_dev_init failed for domain 0, errno Operation not permitted`. No avc denial for sscrpcd,
  and no "kernel RPC message" warning in this boot's dmesg, so the fastrpc.c:1270 guard is not the
  proven source of this EPERM (exact source UNPROVEN). `dumpsys sensorservice` = "No Sensors on the
  device". The kernel also logs `No session available` and fastrpc-cb
  `mem mmap error fd 11/13 ... size 262144` / `remote heap memory region is not added`.
- ION: the vendor libadsprpc requests legacy ION ioctl 0xc0044901; the kernel ion device answers
  `pipa-ion: unsupported ioctl=0xc0044901` (VERIFIED in dmesg).
- DSP firmware: ADSP is running this boot only because /vendor/firmware is an overlayfs with
  upperdir /data/fw_up (adsp/cdsp/slpi files copied at boot, firmware_file label). No init rc or
  script on the device references this overlay, so it is a runtime construct, not a
  reboot-persistent vendor-image solution. The GPU firmware path in /vendor/firmware is unaffected.
- Modules: /vendor/lib/modules still holds 6.12-era modules (vermagic
  6.12.119-android16-...-ab2026120101-4k) - they cannot load on 6.18; `lsmod` is empty. Venus and
  camera are therefore unavailable from the vendor image.
- Camera: 0 devices; provider SIGABRT in CamX::HwEnvironment::Initialize() (camera.qcom.so); it is
  oneshot and no longer restarting.
- Display: activeMode 1800x2880 @120 Hz, panel status reads ret=0 errors=0x00, 0 GPU fault / GPU
  hang / CP protected-mode lines this boot; 0 presentOrValidate errors in this capture (the
  scattering symptom is intermittent and was NOT reproduced here).
- Power/CPU (short snapshot): adsprpcd 11.1 %, adsprpcd audiopd 7.4 %, sscrpcd 7.4 % - the adsprpc
  retry loops burn ~25 % continuously. RAM 7.3/7.7 GB used. vendor.qrtr-ns, hyperos4-eye-comfort
  and pipa-charge-thermal keep restarting.
- Repo: android17-6.18-lts at 44ddead99 = origin. Working tree dirty: staged ci-out artifacts
  (= ci-output 9e60638) and 13 unstaged uapi/netfilter/litmus files (unrelated, untouched).
- Ledger (ranked): 1) sensors chain - adsprpc compat EPERM + ION ioctl + non-persistent DSP
  firmware; 2) vendor modules are 6.12 on a 6.18 kernel; 3) camera provider abort; 4) video
  untested / venus modules unusable; 5) display scattering (intermittent); 6) CPU burn (follows 1);
  7) early DSI reads / touch probe retries.
- Next single action: decode apps_dev_init in the vendor libadsprpc.so (static analysis, no device
  change) to identify the exact ioctl/handle/scalars that return EPERM before instrumenting the
  compat layer.
- Raw evidence: capture/p0-20261218 on the PC (dmesg, logcat, bugreport, boot_b/vendor_boot_b
  dumps, config, pstore, STATE.md). No partition was written and no data wipe was performed.

## P618-016 (attach-payload experiment FAIL; 6.18 venus modules load)

- Hypothesis (LIKELY): the DSP rejects the PROCESS_GROUP attach because the compat layer sent the
  fastrpc session id (fl->client_id = 1/3) instead of the caller tgid; the downstream driver sends
  `int tgid = fl->tgid` for ATTACH/ATTACH_SENSORS (adsprpc.c:2544-2555).
- Evidence (kprobe on fastrpc_internal_invoke via tracefs, no rebuild needed): sscrpcd attach
  `kernel=1 handle=1 sc=0x10000 pd=2` returns `-1` (EPERM); pd comes from fl->pd at +108.
  The kernel guard fastrpc.c:1270 is bypassed in kernel mode and logs nothing, so the -1 is the
  DSP's response (ctx->retval), not a kernel check.
- Change: fastrpc_init_attach sends task_tgid_nr(current) (commit d103a8fdc).
- Build: pipa-build run 50169024009 SUCCESS; ci-output 561176ad for d103a8fdc; Image SHA-256
  03128123...; boot image c78363774c1ef4c1142151397e3e2090a470bf4f493861c93528af7d5f23a40f
  (ramdisk unchanged 56d5232a...) flashed to boot_b (fastboot OKAY); booted (uname build
  2026-12-17 22:10:40 UTC).
- Result: FAIL. After boot (firmware overlay remounted at runtime, ADSP started) attach pd=2 still
  returns -1; attach pd=0 (attachguestos daemon) returns 0x8000041a (an undecoded DSP error code).
  The tgid payload is therefore not the cause of the pd=2 EPERM. The change is kept (it matches the
  downstream ABI) but it is not a fix.
- Same boot, separate result: the 6.18 venus modules from the CI artifact (venus-core, venus-dec,
  venus-enc, videocc-sm8250) insmod cleanly (rc=0) and create /dev/video0 (qcom-venus-decoder) and
  /dev/video1 (qcom-venus-encoder). H.264 encode via screenrecord still fails to configure
  (err=-2147483648), so video is NOT functional yet. The DSP firmware overlay is runtime-only:
  it is gone after a reboot.
- Open: DSP error 0x8000041a is undecoded; the attach requirements (sensor PD authentication /
  PDR-service-locator, remote heap for static PDs) are not established.

## P618-017 (investigation: SLPI vs ADSP for the sensors PD) - no write

- SLPI remoteproc0 starts from the same firmware overlay (`echo start` -> running, mainline
  /dev/fastrpc-sdsp appears). But the vendor stack still targets ADSP domain 0: with
  /dev/adsprpc-smd temporarily hidden and /dev/sdsprpc-smd present (symlink, restored), the
  restarted sscrpcd still logs "default domain:0" and attaches pd=2. The domain is chosen by the
  vendor daemon, not by node presence (VERIFIED).
- Firmware strings: "sensor_pd" appears only in slpi firmware blobs (slpi.b15); adsp blobs carry
  "msm/adsp" and "audio_pd" but no "sensor_pd" string. PD names are supplied by userspace, so this
  does not by itself prove which DSP hosts the sensor PD (UNKNOWN).
- attach to pd=0 (attachguestos) returns 0x8000041a (undecoded DSP error); attach pd=2 returns
  -1 EPERM. Downstream create_static for audio/sensors passes the PD memory from an ION fd
  (adsprpc.c:2682-2775), while the compat layer's create_static requires a DT remote heap
  (cctx->remote_heap_addr) and returns -ENOMEM without it (observed for audiopd every second).
- Conclusion: sensors needs (1) a create_static path that maps the vendor-provided ION memory,
  and (2) an explanation of the PD attach rejection; both are separate kernel changes.

## P618-018 (DSP firmware made persistent in the vendor image; verified after reboot)

- Hypothesis (CONFIRMED): ADSP could only start because /vendor/firmware was a runtime
  overlayfs (upperdir /data/fw_up) with no on-device script recreating it; putting the firmware
  into the vendor image makes ADSP start without any overlay.
- Change (vendor_b content, not in this git tree): extracted the flashed vendor_b fresh
  (fsck.erofs --extract, 2270 entries), removed the 6.12-only modules that cannot load on 6.18
  (camera.ko 37.4 MB, venus-core/dec/enc.ko, videocc-sm8250.ko - all vermagic 6.12.119), copied
  adsp.* (20 files, 20031436 B, SHA-256 verified equal to /vendor/firmware_mnt/image) into
  /firmware, and rebuilt with mkfs.erofs --all-root --mount-point=/vendor
  --file-contexts=<merged_fc> -z lz4hc,level=9.
- Artifact: vendor_p618.img 613928960 B, SHA-256
  CE7B54830E57666A4A1435BAE3AADF8C71908B5B2BF68F06DB939D3A48316DF7, flashed to vendor_b via
  fastbootd (OKAY). Rebooted: boot_completed=1.
- Verified after reboot: /vendor/firmware/adsp.mdt exists in the vendor erofs with label
  vendor_firmware_file and no overlay is mounted; a650_sqe.fw is still present; after
  `echo start > /sys/class/remoteproc/remoteproc2/state` adsp reaches running with the firmware
  from /vendor/firmware (no /data overlay). fastbootd resized vendor_b to the image size
  (613928960 B); rollback to v6 (621293568 B) requires fastbootd to grow it again (group has free
  space).
- Not fixed: ADSP still does not start at boot - remoteproc auto-boots at 0.62 s before /vendor is
  mounted, so adsp.mdt is still ENOENT at that point; a late userspace start trigger is needed
  (e.g. pipa-boot-bake.sh writing remoteproc2/state, since /sys/kernel/boot_adsp does not exist on
  this kernel). Also unchanged: sscrpcd attach pd=2 still returns EPERM.

## P618-019 (late ADSP start from the vendor boot script; verified after reboot)

- Problem (from P618-018): remoteproc auto-boots adsp at 0.6 s before /vendor is mounted, and
  the vendor init writes /sys/kernel/boot_adsp/boot, which does not exist on this kernel.
- Change (vendor_b content): in /vendor/bin/pipa-boot-bake.sh (late_start, su, runs after
  boot_completed) after `sleep 5` add `echo start > /sys/class/remoteproc/remoteproc2/state`.
  Vendor image rebuilt as in P618-018 (same mkfs command, same file-contexts).
- Artifact: vendor_p619.img 613928960 B, SHA-256
  1A7E5791E58182EF019704E02BF7B0D8B247FA01C3C8EB2DB6B488D02F24E75B, flashed via fastbootd
  (OKAY), rebooted.
- Result PASS after reboot: adsp = running without any manual trigger (dmesg "remote processor
  adsp is now up" at 68 s), /dev/adsprpc-smd present. No overlay is involved. slpi and cdsp
  remain offline (their firmware is not in the vendor image).
- Unchanged: sscrpcd attach pd=2 still fails with EPERM; the attachguestos daemon (pd=0) fails
  with ENOENT (DSP error 0x8000041a). "media modules loaded: 0" (the bake script still insmods the
  removed 6.12 module names, silently).
- Note: a first sed attempt failed (toybox sed has no `0,/re/` address); its unmodified image
  ead543f6... was NOT flashed. Only 1A7E5791 was written.

## P618-020 (vendor image now carries the 6.18 venus modules; heap change flashed but unexercised)

- Kernel change acf6a5df8 (built by run 50179448299, ci-output 43acd52e, Image SHA-256
  99D3FB57...): when the DT has no reserved remote heap, create_static allocates a DMA buffer
  sized by the vendor init->memlen, caches it on the channel and frees it with the channel ctx.
  Flashed (boot image 54206464 B, booted, build 2026-12-17 23:08:55 UTC). NOT TESTED: no
  fastrpc_init_create_static_process_impl call was observed in a 10 s kprobe window after boot,
  so the new path has not run yet. No boot regression.
- Vendor change (vendor_p620.img 614088704 B, SHA-256
  D058FADA1F393B119E4B834FE42C676F557415997EBD2D9CEE143EBF8D2ED674): the 6.18 venus-core/dec/enc
  and videocc-sm8250 modules from the matching CI artifact are now in /vendor/lib/modules, so the
  existing pipa-boot-bake insmod lines load them every boot. fastbootd grew vendor_b to
  614088704 B. After reboot: "media modules loaded: 3" in the bake log, lsmod shows venus_enc/
  venus_dec/venus_core/videocc_sm8250, /dev/video0 (qcom-venus-decoder) and /dev/video1
  (qcom-venus-encoder) exist.
- Video still NOT working: screenrecord H.264 configure fails both at 1800x2880 and 720x1280
  (err=-2147483648); logcat shows c2.qti.avc.encoder created but "Interface is not initialized".
  This is now a userspace C2 plugin issue, not a module-loading issue. Playback not tested (no
  test media on device).

## P618-021 (reproduction: presentOrValidate failures on wake; composer latency)

- Steps: wake device (keyevent 224), then 6 fast horizontal swipes + home + screen off/on.
- Evidence (logcat, this boot, kernel acf6a5df8 + vendor_p620): 70 x
  `E SurfaceFlinger: presentOrValidateDisplay 0 presentFence:-1` within ~5 s, clustered on the
  display transitions. SurfaceFlinger (pid 911) and vendor.qti.hardware.display.composer-service
  (pid 749) stayed alive (no crash/restart).
- Same window: `W libbinder.BpBinder PerfMonitor binderTransact: time=331..631ms
  interface=android.hardware.graphics.composer3.IComposerClient code=38` - the composer call is
  very slow (hundreds of ms), consistent with present/validate timing out.
- Kernel side: panel status reads are clean (power=0x9e ret=0, errors=0x00), DSC enabled,
  120 Hz scan-sync; no DPU/DSI error other than the known early panel_prepared -11 retries
  (0.9-7.4 s, resolved at 13.5 s).
- Hypothesis (LIKELY): the presentFence:-1 failures are composer/present latency during display
  on/off and refresh transitions, not a panel failure; the visual scattering correlates with
  these failed presents. Root cause inside the composer service is UNPROVEN.
- Next: instrument which HWC call (code=38) stalls and whether it waits on a DSI command/fence.

## P618-022 (priority focus: auto-rotation, icon jitter, notification text, control center)

Owner priority order set on 2026-12-18: (1) auto sensor orientation, (2) jittering icons,
(3) uneven/jumbled notification-bar text, (4) control center not working.

- Control center: `cmd statusbar expand-settings` opens it and uiautomator shows the complete
  QS tree (WLAN/Mobile data/Brightness/Bluetooth/Airplane/...). Tile taps are flaky: with the
  screen kept awake, one Airplane-mode tap did nothing, the next toggled airplane_mode_on 0->1,
  and a later tap did not toggle it back (restored with `cmd connectivity airplane-mode disable`).
  So the panel works but interaction is unreliable (input or frame timing), not absent.
- Frame stats during a 6-swipe burst (SurfaceFlinger --timestats): 108 frames, 1 missed,
  6 janky, 14 client (GPU) composition frames, average frame duration 3.57 ms, 0 refresh-rate
  switches. A separate burst right after wake produced 70 presentOrValidateDisplay presentFence:-1
  errors; another burst produced 1 - the failure is intermittent.
- Composer binder calls were observed at 331-631 ms for IComposerClient code=38 (P618-021), so
  present/validate latency spikes exist, but the exact HWC call is not identified (UNPROVEN).
- Auto-rotation remains blocked by the sensors/ADSP attach chain (P618-015..P618-020), not by
  display rotation config (framework reports 1800x2880 ROTATION_0, correct density).
- Limitation: this session cannot view images, so screenshot-based visual confirmation of
  jumbled text / jitter is not possible; evidence is limited to logs, UI dumps and counters.
- Next: instrument the HWC call duration (code=38) and check whether the failed presents
  correlate with GPU composition fallback or a fence that never signals.

## P618-023 (display timing measurements: steady-state commits at the 120 Hz budget edge)

- kprobe timings (tracefs), kernel acf6a5df8:
  - dsi_host_transfer n=207, p50 0.05 ms, max 16.7 ms; dpu_encoder_trigger_kickoff_pending max 0.9 ms.
  - Steady state (Settings scroll, 356 commit tails): msm_atomic_commit_tail p50 8.15 ms, p90 8.33 ms,
    max 12.1 ms - the 120 Hz frame period is 8.33 ms, so there is essentially no headroom and
    occasional overruns.
  - Wake path (screen off/on): msm_atomic_commit_tail executed synchronously in the composer
    process with max 604.3 ms and 290.3 ms; wait_flush, flush_commit, commit_planes and
    commit_kickoff all <= 11.4 ms in kworkers.
- presentOrValidateDisplay presentFence:-1 errors (P618-021/022) correlate with the wake/modeset
  transitions, where the composer blocks for hundreds of ms; steady-state frames are ~8 ms.
- Hypothesis (LIKELY): wake/sleep synchronous commits (panel enable/disable) cause the present
  failures and the transient visual corruption; steady-state jank comes from the 120 Hz budget
  being nearly saturated (UNPROVEN). No functional change made.

## P618-024 (UI renderers are hardware-accelerated; wake disable/enable timings)

- Launcher (com.miui.home) renders with Impeller (Vulkan) on "Adreno (TM) 650"; SystemUI renders
  with Skia (OpenGL). Both pipelines are hardware-accelerated, so neither the icon jitter nor the
  notification text issue is explained by a software-rendering fallback (VERIFIED via dumpsys
  gfxinfo).
- Wake breakdown (kprobe, this boot): msm_atomic_commit_tail in the composer process 594 ms,
  of which drm_atomic_helper_commit_modeset_disables 593.8 ms and modeset_enables 300.8 ms;
  drm_atomic_helper_wait_for_fences <= 4.1 ms. Steady-state commit tails (kworkers) stay at
  p50 ~8.1 ms, max 9.5 ms.
- So the long blocks are the panel disable/enable sequences (the nt36532 driver has several
  120 ms waits), not fence waits; whether the sequences can be shortened without panel risk is
  UNPROVEN.

## P618-025 (why sensors attach is rejected: the stock stack waits on PDR)

- The stock pipa DT (official vendor_boot DTB, _ref/official_vendor_boot_dtb.txt) declares
  `qcom,fastrpc-adsp-sensors-pdr` and `qcom,fastrpc-adsp-audio-pdr` on the ADSP fastrpc node.
  The downstream driver (sensors_src/adsprpc.c:5168) waits for the sensor PD through the
  service-locator/PDR framework ("msm/adsp/sensor_pd") when that property is set, before the
  attach invoke.
- Our 6.18 fastrpc has no PDR/service-locator client. With the PD not brought up, the DSP
  rejects attach: pd=2 -> -1 (EPERM); pd=0 -> 0x8000041a (undecoded). The kernel guard is
  bypassed (kernel=1) and payload now matches downstream (tgid).
- This is the central reason the adsprpc-compat approach stalls for sensors (and audio).
  Options, in increasing scope: (a) a minimal PDR/service-locator client for the sensor PD;
  (b) drive create_static first with the vendor-supplied ION memory so the PD exists before
  attach; (c) port the downstream driver. None is a quick fix; (a)/(b) need kernel work.
- No functional change in this entry.

## P618-026 (C2 encoder "Interface is not initialized" - investigation)

- The QTI Codec2 implementation is 32-bit: /vendor/lib/libqcodec2_{base,basecodec,core,platform,utils,v4l2codec}.so,
  used by media.hwcodec (vendor.qti.media.c2@1.0-service).
- libqcodec2_v4l2codec.so contains the hardcoded device paths /dev/video32 and /dev/video33
  (downstream venus node indices), while mainline venus exposes /dev/video0 (decoder) and
  /dev/video1 (encoder) - a real ABI/expectation mismatch.
- Test: created /dev/video32 -> video0 and /dev/video33 -> video1 at runtime and restarted
  media.hwcodec. Result: c2.qti.avc.encoder is still created with "Interface is not initialized",
  and screenrecord still fails to configure. fd sampling of media.hwcodec during creation and a
  kprobe on v4l2_open show the process never opens any V4L2 device at all, so the failure happens
  before device open. No linker/dlopen errors in logcat. The runtime symlinks were removed again.
- Status: root cause UNKNOWN (needs disassembly of the QC2V4l2Codec init path with the recovered
  .gnu_debugdata symbols). Video encode/decode NOT working; playback NOT TESTED.

## P618-027 (owner decisions; synced CC repro capture - flicker did not reproduce)

- Owner decisions: sensors/auto-rotation PARKED (P618-025 remains an open blocker, no PDR port
  now); display flicker / icon jitter / notification text / Control Center become top priority.
- Visual evidence NOT TESTED: no slowmo_*.mp4 or cc.mp4 exists under capture/ (or anywhere under
  D:\KiloCode, or on the device). ffmpeg was installed locally for when the files arrive.
- Capture (PASS): 34 s ftrace window (dpu, drm, drm_msm_atomic, power, binder_transaction,
  sched_switch/wakeup, irq, workqueue; 1,517,250 events) while the host drove the repro:
  idle 10 s, CC open/close x3, CC open and 3 tile taps, collapse. T0 = 11:05:02.6 IST.
  Note: ftrace uses the monotonic clock while /proc/uptime is boottime (offset ~299 s due to
  earlier suspend), so trace timestamps map as trace = wallclock - boot_wall + ~2962.5 at T0.
- Results in the repro window:
  - 711 display commits, each with kickoff AND frame_done; 0 dpu_enc_underrun_cb,
    0 dpu_enc_frame_done_timeout, 0 dpu_enc_phys_cmd_pdone_timeout, 0 dpu_enc_wait_event_timeout,
    0 dpu_vbif_wait_xin_halt_fail (PASS - no DPU/DSI underrun or timeout).
  - No panel disable/enable or refresh scan-sync during the repro (last panel cycle was ~170 s
    earlier). No modeset and no refresh-rate switch logged while opening CC (isolation item d
    answered: CC open does NOT trigger a modeset here, though MiuiRefreshRatePolicy "reset" lines
    appear at each interaction).
  - presentOrValidateDisplay errors in the window: 0 (3 in the whole log, one at 11:07:26 after
    the capture) - the flicker did not reproduce in this run.
  - Backlight sampled at 100 Hz for 4 s across two CC opens: constant 7/4095, 0 pwm events
    (PASS - no backlight flicker in this run).
  - getevent captured no touches because `input tap` injects through InputManager, not evdev;
    tap delivery is therefore only observable via SystemUI reactions (earlier: flaky).
- Interpretation: no evidence that DPU/DSI underrun, panel modeset or backlight changes cause the
  CC flicker in this capture. Remaining hypotheses (UNPROVEN): touch-driven DSI contention from
  the real finger, GPU blur/render artifact in the CC, or an intermittent event not captured.
- Needed to continue: the owner's slowmo/cc videos in capture/, or a repro run with the owner
  present. Everything else in this step is exhausted.

## P618-028 (root cause found for "app restarts when opening CC": SystemUI ANR on a KGSL wait)

- Owner reports the app restarts when opening Control Center. Events buffer shows SystemUI
  ANR + kill + restart twice: 11:18:48 ANR -> 11:18:53 am_kill systemui ("user request after
  error") -> restart, and 11:19:53 ANR -> 11:19:56 kill -> restart. Subject both times:
  "Input dispatching timed out (NotificationShade is not responding. Waited 5000ms for
  MotionEvent ... TOUCHSCREEN ... action=OUTSIDE ...)".
- ANR trace (/data/anr/anr_2026-12-18_11-19-53-024, pulled to capture/p0-20261218/anr-latest.txt):
  - main thread: ViewRootImpl.performTraversals -> destroyHardwareResources ->
    RenderProxy::destroy -> std::future::get -> futex wait.
  - RenderThread: eglDestroySurfaceImpl -> libGLESv2_adreno.so -> gsl_command_waittimestamp ->
    ioctl_kgsl_cmdstream_waittimestampevent -> __ioctl (blocked in the kernel KGSL driver).
- So the userspace chain is: CC surface teardown -> EGL surface destroy -> Adreno/GLES driver
  waits for a KGSL timestamp that does not retire -> RenderThread stuck -> main thread stuck ->
  input dispatch times out -> ANR -> SystemUI killed/restarted (the observed flicker/restart).
- KGSL dmesg: no GPU fault/hang/recovery lines; gpu_busy_percentage 0 %, GPU at max freq
  670 MHz, no faults recorded. KGSL ioctl is 6.18 drivers/gpu/msm/kgsl.c:2017 ->
  adreno_ringbuffer_waittimestamp() (6.18 adreno_ringbuffer.c:387), which waits for a RB event
  via wait_event_timeout and returns -ETIMEDOUT/-EAGAIN afterwards.
- Hypothesis (LIKELY): the vendor Adreno driver's wait-timestamp request is not retired on the
  6.18 KGSL (lost completion / semantic difference vs the 4.19 driver), so teardown blocks.
  Exact defect UNPROVEN; next evidence is a kprobe of the wait (context id, timestamp, timeout,
  retired timestamp).
- Owner context: 4.19 + Coco ROM worked perfectly; the same userspace on 6.18 breaks - so the
  defect is in the 6.18 kernel/driver layer, not the ROM.

## P618-029 (4.19 vs 6.18: the wait-timestamp path is unchanged; next is a snapshot-on-ANR trace)

- Owner states 4.19 + Coco ROM worked perfectly and the same userspace breaks on 6.18.
- Compared the 4.19 reference source (_ref/ksrc_exact/drivers/gpu/msm/adreno_drawctxt.c) with
  6.18: adreno_drawctxt_wait is byte-for-byte the same logic (context->events, wait_callback,
  wait_event_interruptible_timeout, cancel on timeout); kgsl_ioctl_device_waittimestamp_ctxtid
  is at the same kgsl.c:2017 with the same body and adreno_waittimestamp has the same
  detached/invalid/EPROTO handling. So the deprecated wait ioctl semantics did not change
  between 4.19 and 6.18 (VERIFIED by source comparison).
- The vendor driver passes msecs=0x7530 (30000 ms) for the wait (kprobe, P618-018 vintage), so
  any context timestamp that does not retire guarantees a 5 s input ANR.
- Reproduced again: during an aggressive CC open/tap/close loop SystemUI was ANR-killed at
  11:29:28 and 11:29:58 (-800). A 90 s kgsl event trace around it wrapped before the stuck wait,
  so the exact stuck context/timestamp is not yet captured (UNPROVEN).
- Next: snapshot-on-ANR capture - enable a small kgsl event set with a 64 MB buffer and dump the
  trace the moment `am_anr systemui` appears in the events log, so the buffer keeps the seconds
  before the ANR without wrapping loss.

## P618-030 (snapshot-on-ANR tooling ready; ANR did not reproduce in two 150 s runs)

- Built /data/local/tmp/p20-snapshot-on-anr.sh (kept in capture/p0-20261218): enables only
  kgsl_waittimestamp_entry/exit, adreno_drawctxt_wait_start/done, adreno_cmdbatch_submitted/retired,
  kgsl_fire_event, kgsl_irq with a 64 MB buffer, and dumps the trace the moment `am_anr systemui`
  appears in the events log.
- Two aggressive CC open/tap/close runs (150 s each) completed without a SystemUI ANR, so no
  snapshot was taken (no wrap: the full traces are in p20-nosnap.txt, 618 KB; zero
  kgsl_waittimestamp events, i.e. the teardown path was not exercised in those runs).
- The ANR is nondeterministic (3 occurrences earlier, 0 in the last two attempts). The tooling
  is in place to capture the stuck timestamp on the next occurrence.
- No functional change.

## P618-031 (real 4.19 source obtained; deep 4.19-vs-6.18 comparison and COCO compatibility reports)

- CORRECTION to P618-029 and to earlier "4.19 identical" claims: `_ref/ksrc_exact` and
  `_ref/kernel_5cfb321e.tar.gz` are ACK 6.12/6.18 lineage, not 4.19, so those comparisons compared
  the 6.18 tree with itself. The real 4.19 source is now extracted at `_ref/pipa-419-oss` from
  MiCode `Xiaomi_Kernel_OpenSource` branch `pipa-t-oss` (full tarball fetched, 170.5 MB, extracted
  drivers/gpu/msm, drivers/gpu/drm/msm, drivers/char, drivers/media/platform/msm,
  drivers/soc/qcom, sound/soc, techpack/display, techpack/video).
- New reports (docs/):
  - `419_VS_618_KERNEL_COMPARISON.md` - KGSL, display, media, camera, sensors/ADSP, audio/Dolby.
  - `COCO_ROM_419_COMPAT_MATRIX.md` - what the COCO ROM calls, what 4.19 answered, what 6.18 lacks.
  - `ROOT_CAUSE_AND_FIX_PLAN.md` - ranked root causes and the one-change-at-a-time fix plan.
- Key confirmed source-level findings:
  - KGSL: 6.18 pagetable switch uses the KGSL context id instead of CONTEXTIDR and omits
    `cp_invalidate_state` (4.19 `adreno_iommu.c:254-349`); 6.18 removed the 4.19 software
    fault-detect timer (4.19 `adreno_dispatch.c:150-169,2602-2628`); preemption postamble differs
    (4.19 `adreno_a6xx_preempt.c:556-569,796-815`). Ranked LIKELY causes for the stuck
    waittimestamp; exact mechanism still UNPROVEN without the ANR snapshot.
  - Display: 4.19 halves DSC `pic_width` for dual-DSI (`dsi_panel.c:4558-4561`), 6.18 writes the
    full 1800 (`dsi_host.c:1048`) while the panel declares 2 slices; 4.19 always sends 0x28/0x10
    with delays on panel off (`dsi_panel.c:5333`, DTBO:10818), 6.18 skips them and cuts rails;
    4.19 commit tail runs on per-CRTC SCHED_FIFO threads and waits the VSYNC IRQ, 6.18 polls the
    CTL flush register; 4.19 exposes SDE composer properties/ioctls that 6.18 does not.
  - COCO ROM: the confirmed gaps are SDE composer ABI, ADSP sensor PD/PDR + ION heaps,
    /dev/video32/33 + CVP, camera KMD, and audio WSA/SLIMbus/WCD-DSP interfaces.
- No kernel change, no flash, no data wipe in this entry. Next: run diagnostics A1-A5 from
  `ROOT_CAUSE_AND_FIX_PLAN.md` (KGSL ANR snapshot first), then B1 (dual-DSI DSC width) as the
  first isolated kernel experiment.

## P618-032 (root achieved via KernelSU; Phase A started)

- Root method (owner chose the KernelSU manager): the 6.18 kernel already has KernelSU built in
  (`drivers/kernelsu`, `CONFIG_KSU=y`, `CONFIG_KSU_DEBUG` unset), so no kernel change was made.
  KernelSU manager v3.3.2 (32767) was installed, and its `ksud` 3.3.2 (uapi 7) CLI was used to
  patch the current boot_b image: `boot-patch --allow-shell --no-install
  --cmdline 'kernelsu.allow_shell=1'`.
- Why the cmdline: `allow_shell` is a kernel module parameter (drivers/kernelsu/core/init.c:81-85,
  default false outside CONFIG_KSU_DEBUG). ksuinit normally sets it by loading the LKM with that
  parameter, but this kernel has KernelSU built in and the v3.3.2 release has no
  android16-6.18 LKM asset, so the parameter was passed on the kernel command line instead.
- Artifacts: flashed boot image `capture/ksu-patch/ksu_patched_cmdline_boot.img`
  SHA-256 42B149DEF52017377D3128F535640622E8451F5EE86538D3449919AA283ABE37 (kernel unchanged,
  cmdline verified `kernelsu.allow_shell=1`). Recovery image (previous boot_b)
  `capture/p0-20261218/boot_b_acf6a5df8.img` SHA-256
  BB26760445C110E26ED099CA68AC94B5F2C30FF35A552066E97FBD353DCA0D58.
- Result PASS: booted the same kernel release `6.18.68-android16-6-g3a452cfdd7ca-Elaina-4k`,
  slot _b, and `/system/bin/su -c id` returns `uid=0(root) gid=0(root) context=u:r:ksu:s0`.
  dmesg confirms `KernelSU: sys_execve su found` / `ksu fd installed`.
- Phase A partial (root probe, this boot):
  - A4 (composer ABI): `/sys/class/drm/card0-DSI-1/` exposes only generic DRM attrs
    (connector_id, dpms, edid, enabled, modes, power, status); all vendor SDE attrs
    (disp_param, dynamic_fps, doze_brightness, panel_info, mipi_reg, oled_pmic_id, wp_info,
    disp_pcc, disp_count) are ABSENT - CONFIRMED interface gap.
  - A5 (Dolby): service `pipa-dolby-hal-bridge` starts; `MI-SF` logs
    `debug.config.media.video.dolby_vision_suports == false`; no DMS/HAL error captured yet -
    PARTIAL.
  - Sensors: `dumpsys sensorservice` still "No Sensors on the device"; sscrpcd sensorspd
    14.8 %, sscrpcd 15.0 %, adsprpcd audiopd 14.3 % CPU - CONFIRMED unchanged.
  - KGSL: `/sys/kernel/debug/kgsl/events` empty; gpu_model Adreno650v3, busy 5 %; no ANR
    capture yet - A1 NOT TESTED.
  - A2 (DSC PPS bytes) and A3 (panel off-sequence) NOT TESTED yet.
- No data wipe, no SELinux change. boot_b was written from a hash-verified image with the
  previous boot_b retained as recovery.

## P618-033 (A1 attempt: no ANR snapshot; CC interaction hang reproduced without am_anr)

- Ran the p20 snapshot-on-ANR script as root (kgsl_waittimestamp/drawctxt/cmdbatch/irq events,
  64 MB buffer) and drove 15 Control Center open/tap/close cycles.
- Result: the host adb shell running the loop did not return within 240 s (the UI hang
  reproduced), but no `am_anr systemui` event was logged, so no snapshot was taken (trace had
  17 lines, zero KGSL events). The script itself was then found frozen with tracing_on=1 -
  consistent with device suspend stopping its sleep timer - and was killed and cleaned up
  (tracing_on=0, events disabled).
- A1 is NOT CAPTURED yet. Next: keep the screen awake (`svc power stayon true`) and also trigger
  the snapshot on input-dispatch timeout events, not only on am_anr.

## P618-034 (A1 CAPTURED: RenderThread waits on ctx=8 ts=38236 that never retires)

Method: root (P618-032), screen kept awake, p20 snapshot script (kgsl wait/drawctxt/cmdbatch/irq
events, 64 MB buffer), 10 Control Center open/tap/close cycles. Snapshot taken on the events-log
trigger at 14:09:17 IST; 26,571 trace lines pulled to
`capture/ksu-patch/p20-snap.txt` (SHA-256 recorded by the file).

Evidence (RenderThread-3104, all from the trace):
- t=355.041: `kgsl_fire_event ctx=8 ts=38235 type=retired cb=gpumem_free_func` - 38235 retired.
- t=358.642: `kgsl_waittimestamp_entry ctx=8 curr_ts=38235 ts=38236 timeout=4294967295`
  then `adreno_drawctxt_wait_start`.
- t=361.363: `adreno_drawctxt_wait_done status=-512` (-ERESTARTSYS), `waittimestamp_exit
  result=-512`, event `ts=38236 type=cancelled age=680 cb=wait_callback`.
- t=361.378: RenderThread immediately retries the same wait (same curr_ts/ts).
- No `adreno_cmdbatch_submitted` or `retired` for ctx=8 ts=38236 anywhere in the trace; the
  trace ends with ctx=7 submissions/retirements on rb_id=2 still progressing normally.
- `timeout=4294967295` means the vendor passed 0; 4.19 also maps 0 to an infinite wait
  (`adreno_drawctxt.c:160-169`), so this is NOT a 4.19-vs-6.18 difference.

Interpretation (LIKELY): the vendor GL driver waits on a context timestamp (38236) that is
never submitted to KGSL on this kernel, so the wait only ends when a signal interrupts it and
is then retried - exactly the 5 s input-ANR chain. Whether 38236 is a cmdbatch timestamp the
vendor expected to be allocated or a syncobj/timeline value the 6.18 driver does not advance is
UNPROVEN. Next: dump `/sys/kernel/debug/kgsl/events` and per-context submit/retire counters at
the stuck moment, and check the vendor driver's syncobj usage (H4/H5 in
`419_VS_618_KERNEL_COMPARISON.md`).
- Vendor syncobj usage (string scan of `_ref/port_vendor/lib64/libgsl.so`): the driver
  references `IOCTL_KGSL_TIMELINE_CREATE/DESTROY/QUERY/SIGNAL/WAIT`,
  `IOCTL_KGSL_SYNCSOURCE_CREATE_FENCE/SIGNAL_FENCE`, `gsl_command_issueib_timeline_sync`,
  `gsl_multiple_wait_timelines`, `gsl_timeline_*` and `gsl_syncobj_*` alongside the legacy
  `IOCTL_KGSL_DEVICE_WAITTIMESTAMP(_CTXTID)`. So the stuck 38236 may be a timeline/syncobj
  value, not a cmdbatch timestamp - to be decided with the events dump.

## P618-035 (p22: stuck wait follows a burst of GPUOBJ frees; timestamp 41759 was never submitted)

- Capture: `/data/local/tmp/p22/` on device (trigger=`stuck-wait`, status=done; trace, dmesg,
  logcat, ps, stacks). p22 probes the real per-ioctl handlers (kallsyms confirms
  kgsl_ioctl_device_waittimestamp_ctxtid, rb_issueibcmds, submit_commands, gpuobj_free,
  drawctxt_destroy) with kretprobe return values.
- Evidence (RenderThread-3094, ctx=7):
  - t=439.26: 17 consecutive `kgsl_ioctl_gpuobj_free` calls (GPU memory teardown).
  - t=442.00 onward: `kgsl_waittimestamp_entry ctx=7 curr_ts=41758 ts=41759 timeout=4294967295`
    repeatedly. Each wait ends `status=-512` (ERESTARTSYS) and is retried; the ioctl kretprobe
    shows `ret=0xfffffffffffffe00` (-512).
  - No `adreno_cmdbatch_submitted` for ctx=7 ts=41759 anywhere in the trace; `curr_ts` never
    advances past 41758 during the capture.
- Interpretation (LIKELY): the vendor teardown queues asynchronous GPU memory frees and then
  waits for the timestamp associated with those frees. On 6.18 that timestamp (41759) is a
  future value that is never issued because no further cmdbatch is submitted, so the wait only
  ends when a signal interrupts it and is then retried - the 5 s input-ANR chain observed in
  P618-028/P618-034. The exact 6.18 timestamp-allocation site (gpuobj_free /
  kgsl_mem_timestamp_queue vs 4.19) is the next code check, UNPROVEN.
- No kernel change, no flash, no data wipe in this entry.

## P618-036 (p22 re-analysis: stuck ts was queued, never submitted; 4.19 has no BINDOBJ path)

- Re-analysed the pulled p22 capture (`capture/ksu-patch/p22-trace.txt`, trigger `stuck-wait`) and
  compared the timestamp paths in both trees.
- Trace evidence:
  - The only ctx=4 activity in the 17 s before the stuck wait is sync draw objects:
    `adreno_cmdbatch_queued: ctx=4 ts=0 flags=none` repeated (queue depth 1 each time, from
    `kgsl_ioctl_gpu_command` with ret=0). No ctx=4 cmdbatch is queued, submitted or retired in
    the whole window.
  - The wait `ctx=4 curr_ts=37629 ts=37630` slept (did not return -EINVAL) and only ended with
    -ERESTARTSYS (-512), so `kgsl_add_event` accepted it. Per `kgsl_events.c` the future-ts
    check only passes when `ts <= drawctxt->timestamp` (QUEUED), so 37630 was already assigned
    to a drawobj but never reached a ringbuffer (no `kgsl_issueibcmds` /
    `adreno_cmdbatch_submitted` for it anywhere in the trace).
- Source comparison (no difference found in the ABI paths):
  - gpuobj free-on-timestamp identical: 4.19 `kgsl.c:2238-2258` vs 6.18 `kgsl.c:2686-2706`.
  - `kgsl_add_event` queued-ts validation identical: 4.19 `kgsl_events.c:250-256` vs 6.18
    `kgsl_events.c:252-258`.
  - `get_timestamp` identical: 4.19 `adreno_dispatch.c:1010-1028` vs 6.18
    `adreno_dispatch.c:912-930`.
- 6.18-only retirement dependency: BINDOBJ. `drawctxt_queue_bindobj` assigns a timestamp
  (6.18 `adreno_dispatch.c:1069-1082`) and `drawqueue_retire_bindobj` only retires it after
  `kgsl_drawobj_bind_callback` sets `KGSL_BINDOBJ_STATE_DONE` (6.18
  `adreno_dispatch.c:253-276`). `GPU_AUX_COMMAND`/`kgsl_drawobj_bind`/`BINDOBJ` do not
  exist anywhere in the 4.19 tree, so a bind op whose MMU completion never fires can hold a
  timestamp queued forever on 6.18 but cannot on 4.19. LIKELY, mechanism UNPROVEN.
- Next: p23 capture - trace from before a SystemUI restart (whole process lifetime), probes on
  `_retire_timestamp`/`_retire_timestamp_only`/`kgsl_drawobj_bind_callback`/
  `adreno_dispatcher_issuecmds`/`adreno_ringbuffer_submitcmd` plus gpu_command and
  waittimestamp args/returns, 128 MB buffer, dump at the stuck wait.
- No kernel change, no flash, no data wipe in this entry.

## P618-037 (p23: stuck wait is the NEXT timestamp whose submission fails with -EFAULT)

- Capture: `p23.sh` run as root, 128 MB buffer, tracing started before a SystemUI
  restart (pie 21413 -> 31710) so the whole process lifetime is in the trace (97 MB captured,
  trigger `stuck-wait`, artifacts pulled to `capture/ksu-patch/p23/`). Probes: kprobes on
  `_retire_timestamp`/`_retire_timestamp_only`/`adreno_dispatcher_issuecmds`/
  `adreno_ringbuffer_submitcmd`/`kgsl_drawobj_bind_callback` plus gpu_command/waittimestamp
  args and returns; all KGSL submission/sync/mem/context/fault events enabled.
- Evidence (RenderThread-31802, ctx=4):
  - 1534.652: ts=40943 queued, submitted, retired normally (curr_ts=40943).
  - From 1534.661: repeated `kgsl_ioctl_gpu_command` calls with user timestamp 40944
    (cmds=2..4, syncs=1). Every call returns -EFAULT (kretprobe ret=-14); no
    `adreno_cmdbatch_queued` for ts=40944 is ever emitted.
  - Vendor logcat at the same time: `Adreno-GSL: <gsl_ldd_control:565>: ioctl fd 113 code
    0xc040094a (IOCTL_KGSL_GPU_COMMAND) failed: errno 14 Bad address`.
  - Afterwards `kgsl_waittimestamp_entry ctx=4 curr_ts=40943 ts=40944 timeout=4294967295`,
    interrupted (-512) and retried forever -> SystemUI input ANR.
  - Memory frees on past timestamps complete immediately in the same run
    (`kgsl_mem_timestamp_queue ... free_ts=408xx` followed by
    `kgsl_mem_timestamp_free ... free_ts=0`), so the free path itself works.
- Conclusion: the stuck timestamp is the next *user* timestamp the vendor is trying to submit;
  the submission fails in a `copy_from_user` of the gpu_command lists, and the vendor waits on
  the timestamp anyway. Root cause is why the user pointer becomes unreadable on 6.18
  (UNPROVEN: stale/unmapped ibdesc or sync buffer in the vendor, possibly tied to free timing
  differences between the trees).
- Next: p24 - kprobes fetch all gpu_command pointers/sizes plus the per-entry copy functions
  (`kgsl_drawobj_cmd_add_ibdesc_list`/`_add_ibdesc`/
  `kgsl_drawobj_sync_add_syncpoints`/`_add_sync`), and at trigger dump the RenderThread
  process maps to check whether the failing pointer range is mapped.
- No kernel change, no flash, no data wipe in this entry.

## P618-038 (ROOT CAUSE CANDIDATE: cmdsize > sizeof(kgsl_command_object) is rejected by 6.18, accepted by 4.19)

- Capture: `p24.sh` run as root with 128 MB buffer from before a SystemUI restart (pie 8230 ->
  11901), trigger `timeout-20min` (no stuck wait this run) - but the failing submissions are in
  the trace. Artifacts: `capture/ksu-patch/p24/` (87 MB trace).
- kprobe on `kgsl_ioctl_gpu_command` fetching `cmdlist/cmdsize/numcmds/objlist/objsize/
  numobjs/synclist/syncsize/numsyncs/context_id/timestamp`, plus a kretprobe on the return.
  Paired cmdsize/count -> return value over the whole run:
  - cmdsize=32,  count=1 -> ret=0      (6655)
  - cmdsize=64,  count=2 -> ret=-14    (2381)
  - cmdsize=96,  count=3 -> ret=-14    (9543)
  - cmdsize=128, count=4 -> ret=-14    (4619)
  - cmdsize=160, count=5 -> ret=-14    (5)
  - (one 96/3 succeeded)
  The vendor logcat confirms: `Adreno-GSL: ioctl ... IOCTL_KGSL_GPU_COMMAND failed: errno 14
  Bad address`.
- Source proof of the 4.19-vs-6.18 difference:
  - 4.19 `kgsl.h:597-606` `kgsl_copy_from_user(dest, src, ksize, usize)`: `copy =
    min(ksize, usize)`; copies only that, never touches the remaining user bytes.
  - 6.18 `kgsl_drawobj.c:1466-1503` `kgsl_drawobj_cmd_add_cmdlist` calls
    `copy_struct_from_user(&obj, sizeof(obj)=24, ptr, size)`: when `size > 24` the kernel
    copies 24 bytes and then `check_zeroed_user(ptr+24, size-24)` - it READS the tail. A fault
    there returns -EFAULT, non-zero data returns -E2BIG.
  - The vendor submits 32-byte-stride IB descriptors with `cmdsize = count*32` (0x20/0x40/0x60/
    0x80/0xa0). 4.19 copied 24 bytes per entry and never read the tail, so it worked; 6.18 reads
    the tail and the submission fails. Same pattern exists in
    `kgsl_ioctl_gpu_command` -> `kgsl_drawobj_cmd_add_memlist` (objsize) and
    `kgsl_drawobj_sync_add_synclist` (syncsize).
- Consequence: the vendor retries the failed submit, never gets timestamp 40944 (or 37xxx)
  queued, then blocks forever in `IOCTL_KGSL_DEVICE_WAITTIMESTAMP_CTXTID` on that timestamp ->
  RenderThread ANR -> Control Center / StatusBar / NotificationShade hangs.
- Candidate single fix (NOT built or flashed yet): in the 6.18 list parsers, clamp the effective
  user size to the kernel struct size before `copy_struct_from_user` (restoring 4.19
  semantics), i.e. `size = min(size, sizeof(obj))` in `kgsl_drawobj_cmd_add_cmdlist` (and the
  same guard for memlist/synclist), keeping the existing stride of `sizeof(obj)`.
- No kernel change, no flash, no data wipe in this entry.

## P618-039 (B4a: clamp cmdlist size to struct size - built via CI, pending flash/test)

- Change (single KGSL change): `kgsl_drawobj_cmd_add_cmdlist` in
  `drivers/gpu/msm/kgsl_drawobj.c` now clamps `size = min(size, sizeof(struct
  kgsl_command_object))` before `copy_struct_from_user`. Rationale in P618-038: 4.19
  `kgsl_copy_from_user` copied only the min prefix and never touched the tail; 6.18 read and
  zero-checked the tail, which faults for the vendor's larger `cmdsize`.
- Port gate: recorded in `docs/PORT_GATE.md` section 1 (KGSL). One owner, no new node, no
  config change.
- Expected verification: after CI build + flash to slot B, a p24-style capture shows
  `cmdsize=64/96/128` submissions returning 0 (or a different, diagnosable error) instead of
  -EFAULT, and no infinite waittimestamp on the next timestamp.
- No flash, no data wipe yet in this entry.

## P618-040 (B4a VERIFIED: cmdlist size clamp fixes the -EFAULT and the Control Center hang)

- Build: CI run for 8ee4a137d, ci-output 3f075777, Image SHA-256
  5192bd313ca5c0c623339312bd34e21812792355415bcbb6c1afa595136c3872 (matches ci-out/SHA256SUMS).
- Boot image: repacked from the running KernelSU boot (cmdline kernelsu.allow_shell=1 kept) with
  magiskboot on device; kernel inside the repacked image verified by unpack+hash = the CI Image
  hash above. Flashed image `capture/ksu-patch/boot_b_8ee4a137d.img` SHA-256
  dd8c5bdea6731fa5aa27987abc0c24417631b5640ad2b115f59e8131bb037a57 to slot B only.
  Recovery image remains the previous boot (42b149def52017377d3128f535640622e8451f5ee86538d3449919aa283abe37).
- First repack attempt (16:00) had the kernel written before magiskboot unpack overwrote it, so
  the first flash still ran the old kernel (uname -v unchanged). Corrected repack order,
  verified the embedded kernel hash before re-flashing.
- Boot: sys.boot_completed=1, uname -v `Fri Dec 18 10:21:25 UTC 2026` (new CI build),
  release 6.18.68-android16-6-g3a452cfdd7ca-Elaina-4k, KernelSU root still active
  (u:r:ksu:s0).
- Verification capture `p25.sh` (3 min, CC loop, kprobes on kgsl_ioctl_gpu_command entry/exit):
  - before (p24, old kernel): cmdsize/count 64/2, 96/3, 128/4, 160/5 -> -EFAULT (thousands);
    32/1 -> 0.
  - after (p25, new kernel): 32/1 -> 0 (4372), 64/2 -> 0 (443), 96/3 -> 0 (1600),
    128/4 -> 0 (749), 160/5 -> 0 (2). Zero -EFAULT, zero stuck waits (no result=-512).
  - Owner confirmed the Control Center works after the flash.
- Result: PASS. Root cause CONFIRMED: 4.19 `kgsl_copy_from_user` copied only
  `min(cmdsize, sizeof(struct kgsl_command_object))`; 6.18 `copy_struct_from_user` read and
  zero-checked the tail, so the vendor's larger cmdsize returned -EFAULT, the timestamp was
  never queued, and RenderThread waited forever in waittimestamp -> SystemUI input ANR.
- No data wipe, no SELinux change, slot B only.

## P618-041 (alarm-triggered SystemUI restart loop: missing MiPalette in the island plugin - not a kernel crash)

- Report: owner opened the clock app, an alarm ran, then the tablet showed the clock appearing
  and disappearing every ~2 s and could not be unlocked.
- Evidence (root shell): no kernel panic, no GPU fault, no KGSL error in dmesg; uptime kept
  increasing (no kernel reboot). The events log shows com.android.systemui crashing and
  restarting every ~3.5 s (PIDs 2735, 25862, 26181, 26487, 26791, ..., 32212) with:
  `java.lang.Error: MiPalette unavailable on debug/root build` at
  `miui.systemui.dynamicisland.module.utils.MiPaletteUtils.ensureAvailable` caused by
  `ClassNotFoundException: miuix.mipalette.MiPalette` on the plugin classpath
  `[MIUISystemUIPlugin.apk, /system/lib64, /system_ext/lib64]`.
  Trigger chain: alarm data -> `DynamicIslandWindowView.addDynamicIslandDataSuspend` ->
  `IslandTemplateFactory` -> MiPalette.
- Class location scan (unzip over every /product, /system_ext, /system apk/jar): MiPalette is
  packaged in `/system_ext/priv-app/MiuiSystemUI/MiuiSystemUI.apk` and several MIUI apps, but
  NOT in `MIUISystemUIPlugin.apk`, whose classloader does not include the host APK. This is a
  ROM packaging/version mismatch in the COCO ROM, independent of the kernel (same APK set runs
  under 4.19). Earlier logs (p0, p22, p23, p24 captures) contain zero MiPalette occurrences, so
  this is the first time the alarm island template was built.
- Recovery applied: `am force-stop com.android.deskclock` -> SystemUI stable again (same PID
  for 45+ s), tablet usable.
- Mitigation attempt REFUTED: `setprop persist.sys.feature.island 0` + SystemUI restart - the
  property is reset to 1 at SystemUI start, so the island cannot be disabled this way.
  Remaining options are ROM-side (patch the plugin APK classpath) or avoid alarm island data
  (not desirable). If it loops again: force-stop the clock app or reboot.
- Not caused by the KernelSU root or by the P618-039/040 KGSL change: the exception is a
  userspace class-loading failure in the ROM plugin.
- No kernel change, no flash, no data wipe in this entry.

## P618-042 (owner session: ReVanced Manager installed; BT/USB/sound triage)

- Owner report: display flicker, scattered text, Control Center/status bar issues RESOLVED
  (the P618-039/040 KGSL fix). Open: Bluetooth won't turn on, no USB file-transfer popup,
  "safe mode" crashing, sound effects crashing.
- Action taken: installed `vanced.to_revanced_manager_plus_v3.6.25.apk` from the Pipa folder
  via `adb install -r` -> Success.
- Bluetooth (root evidence): `/vendor/etc/vintf/manifest.xml` declares the HIDL HAL
  `android.hardware.bluetooth@1.0::IBluetoothHci/default` (hwbinder), but the Android 16/17
  framework asks servicemanager for the AIDL `android.hardware.bluetooth.IBluetoothHci/default`
  ("Could not find ... in the VINTF manifest. No alternative instances declared in VINTF").
  Result: `vendor.bluetooth-1-0-qti` is SIGKILLed by the bluetooth uid in a loop,
  `BluetoothSystemServer` crashes on every enable (10 crashes logged, state OFF). This is a
  system/vendor HAL generation gap (HIDL vendor vs AIDL framework), not a kernel driver fault.
- USB: `sys.usb.config=adb` by default and no chooser popup. `svc usb setFunctions mtp`
  switches the gadget to MTP and Windows immediately enumerates `Xiaomi Pad 6` as a WPD
  device (Status OK) while adb stays connected - so file transfer itself works; only the
  popup/default function selection is missing. USB connect events also line up with
  SystemUI crashes (charging island -> MiPalette, P618-041), which matches the reported
  "safe mode" crash loop.
- Sound effects: `com.miui.misound` crashes with `java.lang.RuntimeException: Cannot
  initialize effect engine for type: ec7178ec-e5e1-4432-a3f4-4657e6795210 Error: -3`
  (AudioEffect). Vendor soundfx libs are present (including `libmisoundfx.so`); the effect
  cannot be created on this audio HAL - same audio-effects gap class as the earlier Dolby
  finding.
- No kernel change, no flash, no data wipe in this entry.

## P618-043 (owner: installed the working KSU modules from resources/, except adreno)

- Installed with `ksud module install` (root), excluding `adreno819_pipa_full_driver.zip`
  as instructed:
  - `pipa_pen_keyboard_hyperos_fix` v5.4 (Pen & Keyboard HyperOS fix: 120 Hz boot,
    pen Mode 14, palm rejection, pogo keyboard; overlays product/system_ext/vendor)
  - `pipa_charge_thermal_compat` v1.3 (charge thermal keeper)
  - `pipa_bt_a2dp_primary_policy_v1_1` v1.1 (A2DP DSP policy bridge)
- Rebooted; `ksud module list` shows all three enabled (pen module mounted). Owner asked to
  verify pen/keyboard and charging behavior.
- Bluetooth after reboot: still OFF. `vendor.bluetooth-1-0-qti` still SIGKILLed in a loop
  (4 times since boot) and the AIDL `IBluetoothHci` lookup still fails (P618-042), so the
  A2DP module cannot take effect until the BT HAL gap is fixed.
- Other owner-reported items still open: YouTube/Vanced video playback error (Venus decode
  modules are 6.12-only), camera app crash (CamX), Dolby/effects, no sound, rotation sensor
  (no sensors service). These are the v6 ROM work items tracked in COCO_ROM_V6_FIX_PLAN.md.
- No kernel change, no flash, no data wipe in this entry.

## P618-044 (evidence: modules partially ineffective, YouTube codec+audio failure, 144 Hz capped)

- KSU modules (P618-043) are active but partially ineffective on this ROM: the pen module
  overlays `/product/etc/device_features/pipa.xml`, and no `pipa.xml` exists anywhere on
  this ROM (find over product/system_ext/system/vendor/odm is empty). The vendor HIDL/AIDL gaps
  below are unaffected by these modules.
- YouTube (com.vanced.android.youtube, ReVanced) playback error captured from logcat:
  - video: `CCodec: allocate(c2.qti.vp9.decoder)` fails -
    `QC2CompStore: could not find caps for component c2.qti.vp9.decoder`,
    `QC2Interface: Interface(c2.qti.vp9.decoder) is not initialized` ->
    `MediaCodecRenderer: Failed to initialize decoder` -> "There was a problem while
    playing".
  - audio: `Cannot create AudioTrack` / `UnsupportedOperationException` from
    AudioTrack creation - no audio sink at all.
  - Note: the Venus modules are OUR 6.18 builds and ARE loaded (lsmod: venus_core,
    venus_dec, venus_enc, videocc_sm8250; vermagic matches 6.18.68...; /dev/video0/1 exist;
    venus firmware present), so the failure is in the codec2 component caps/audio, not in
    module loading.
- No sound (owner): audioserver (pid 924, u:r:audioserver:s0) cannot find
  `android.hardware.audio.core.IModule/default`. `/vendor` provides only HIDL
  `android.hardware.audio@6.0::IDevicesFactory/default` (service running, pid 774). Same
  HIDL-vs-AIDL generation gap as Bluetooth (P618-042). Dolby/misound effect crashes have the
  same audio-HAL root.
- 144 Hz: the kernel/display DO support it - `dumpsys display` lists
  `supportedRefreshRates [144.00002, 120.00001, 90.0, 60.000004]` with DisplayMode id=2 at
  144 Hz. It was capped by `settings peak_refresh_rate=120` and
  `persist.sys.smartpower.limit.max.refresh.rate=120`; both were set to 144 (owner to
  verify the Settings entry).
- Open items unchanged: rotation sensor (sensors service absent), camera (CamX provider
  crash), Bluetooth, audio.
- Answer to "why not use the 4.19 hardware codec": a 4.19 kernel module cannot be loaded into
  6.18 (kernel ABI/vermagic differ); the maintained path is the 6.18 Venus driver, which is
  already loaded. The 4.19 msm_vidc stack would have to be fully ported to 6.18.
- No kernel change, no flash, no data wipe in this entry.

## P618-045 (144 Hz option: ROM reads yingtian.xml; /product KSU overlay not applied; BT not adb-fixable)

- The ROM's device_features file is `/product/etc/device_features/yingtian.xml` (a different
  device codename), not pipa.xml - so the pen module's pipa.xml overlay can never affect
  Settings. The 144 Hz entry is absent from its `fpsList` (only 120/90/60).
- Prepared an overlaid yingtian.xml with `<item>144</item>` added to fpsList and placed it in
  the pen module at `product/etc/device_features/yingtian.xml`, then rebooted.
  VERIFIED NOT APPLIED after reboot: `/product/etc/device_features/` still has only the
  original yingtian.xml (md5 04439cf0..., 42215 B) and no pipa.xml; i.e. KernelSU here does not
  mount the module's /product overlay (`mount` shows no overlayfs either). The 144 Hz
  settings entry therefore needs a /product-capable mount (metamodule/overlayfs) or a ROM
  rebuild, not adb.
- `settings peak_refresh_rate` is reset to 120 at boot even after setting 144 (a MIUI service
  reapplies it); `persist.sys.smartpower.limit.max.refresh.rate` stayed 144. The kernel does
  support 144 Hz (DisplayMode id=2).
- Bluetooth: no AIDL `android.hardware.bluetooth.IBluetoothHci` implementation exists
  anywhere in the ROM (only the HIDL `android.hardware.bluetooth@1.0-service-qti` binary and
  its VINTF entry). Adb cannot create a HAL implementation, so BT requires a ROM-side AIDL BT
  HAL (v6 item). Same for audio (HIDL audio@6.0 vs AIDL audio core module).
- No kernel change, no flash, no data wipe in this entry.

## P618-046 (meta-overlayfs: installed; manual seed caused a boot failure; recovered; overlay NOT verified)

- Installed `meta-overlayfs` v1.3.1 (KernelSU-Modules-Repo/meta-overlayfs, downloaded with the
  local gh CLI) via `ksud module install`. It runs as a metamodule (ext4 modules.img mounted
  at /data/adb/modules/meta-overlayfs/mnt) but its image starts EMPTY, so no module content is
  overlaid (verified: /product still plain erofs, no overlayfs mounts).
- Tried to seed the 144 Hz yingtian.xml into the metamodule image manually. RESULT: next boot
  failed - black screen with red flashes. Recovered without flashing: KernelSU's early adbd
  came up after ~2 min, removed the seeded directory from the image, rebooted, and the system
  boots again (sys.boot_completed=1).
- Lesson: do NOT seed the metamodule image by hand. The supported flow is installing the
  modules through the metamodule (its metainstall.sh migrates content), which was not done.
- Verification status before the final ROM build approval:
  - KGSL cmdlist clamp: VERIFIED (P618-040, multi-IB submits pass, Control Center works).
  - 144 Hz Settings option: NOT verified (needs /product overlay through the supported flow
    or a ROM rebuild; kernel supports 144 Hz).
  - Bluetooth / audio: NOT overlay-fixable - the ROM has no AIDL BT HAL and no AIDL audio
    core module (only HIDL implementations), so a v6 ROM change is required.
- The device is currently booted with the metamodule installed but empty (no effect).

## P618-047 (KSU module validation on this kernel; meta-overlayfs disabled)

- Per owner request, validated every installed KSU module on this kernel
  (details in docs/KSU_MODULES_V6.md):
  - `pipa_pen_keyboard_hyperos_fix`: /vendor idc+keylayout overlays applied (md5 match),
    /system_ext scripts present, service.sh running; /product device_features NOT applied.
    PARTIAL.
  - `pipa_charge_thermal_compat`: service runs but logs "battery cooling node unavailable"
    every minute; this kernel has only cpufreq-cpu0/4/7, kgsl and ath11k_thermal cooling
    devices. INEFFECTIVE on this kernel.
  - `pipa_bt_a2dp_primary_policy_v1_1`: /vendor audio policy overlay applied (md5 match),
    system.prop set; cannot be effective while Bluetooth is OFF and no audio output exists.
    UNVERIFIED.
- `meta-overlayfs` v1.3.1: after the P618-046 boot failure and label problems in the
  supported flow, it is now DISABLED (disable flag present); the tablet boots normally
  (sys.boot_completed=1). The 144 Hz device_features change could not be applied this way.
- v6 assurance: modules will only be baked after the 5-point checklist in
  docs/KSU_MODULES_V6.md passes on the target kernel.
- No kernel change, no flash, no data wipe in this entry.

## P618-048 (144 Hz pinned and modules cleaned; first drafts for BT/audio/video modules)

- 144 Hz now ACTIVE: the pen module's service.sh was modified (backup kept as
  service.sh.orig-120pin) to pin the 144 Hz display mode instead of 120 Hz
  (trigger_144hz, watchdog re-triggers when baseModeId != 2). After reboot:
  `mActiveSfDisplayMode ... peakRefreshRate=144.00002` and
  `settings peak_refresh_rate=144.0`. The Settings chooser entry still depends on the
  ROM's yingtian.xml fpsList (ROM rebuild item).
- Module cleanup: `pipa_bt_a2dp_primary_policy_v1_1` and `pipa_charge_thermal_compat`
  marked remove and gone after reboot (both failed functional validation, P618-047).
  Remaining: `pipa_pen_keyboard_hyperos_fix` (now pinning 144 Hz) and `meta-overlayfs`
  (enabled, empty image; its install flow is the only supported way to add /product files).
- First drafts written for the v6 modules in `resources/ksu-modules/v6/` (not installed):
  - `pipa_bt_aidl_gap`: sepolicy rules for the observed bluetooth denials; README states
    it cannot provide the missing AIDL IBluetoothHci HAL (BT stays broken).
  - `pipa_audio_effects_trim`: install-time overlay of audio_effects.xml without the
    effect that crashes misound; README states it does not restore sound (AIDL audio module
    missing).
  - `pipa_video_codec_probe`: collects media_codecs XMLs and reports the VP9 hardware
    decoder entries; no overlay yet.
- BT APEX check: Bluetooth.apk (CP2A.260605.016) contains no HIDL HCI client (only RIL HIDL
  base), confirming there is no property/config fallback to the HIDL vendor HAL.
- No kernel change, no flash, no data wipe in this entry.

## P618-049 (web + OS2/OS4 port check for BT and audio: downgrade or shim required)

- Owner asked to find a solution on the web or port from COCO OS4 / original OS2 where it worked.
- Web check: the AOSP Bluetooth stack still contains a HIDL HCI backend source file
  (packages/modules/Bluetooth system/gd/hal/hci_backend_hidl.cc, "Trying to find a HIDL
  interface"), but the installed APEX (Bluetooth@CP2A.260605.016) exposes no property or
  string to select it (dex strings scanned: only persist.bluetooth.* feature keys, no
  hci_backend switch). The backend is a build-time choice, so there is no runtime flag.
- Port analysis:
  - OS2 original (Android 14-era): its Bluetooth/audio frameworks still support HIDL, which
    is exactly what /vendor provides (bluetooth@1.0, audio@6.0). This is why everything
    worked there with the same vendor HALs.
  - COCO OS4 (Android 17): the AIDL-only APEX/framework is the current blocker; the vendor
    HAL generations are unchanged, so the port itself cannot provide the AIDL services.
- Concrete v6 options (ROM-side, need owner decision):
  1. Downgrade the Bluetooth APEX and the audio framework to HIDL-capable versions, or
  2. Build/ship AIDL BT and audio core HAL shims over the existing HIDL vendor HALs.
- No kernel change, no flash, no data wipe in this entry.

## P618-050 (owner correction: the 144 Hz Settings entry was visible on the same ROM with 4.19)

- Owner confirms the 60/120/144/auto entry under Display settings was visible on the SAME
  COCO ROM running the 4.19 kernel. That means the entry is not gated by the stock
  yingtian.xml content alone; on that install the pen module's pipa.xml (and refresh
  settings) were actually overlaid, which requires a working /product mount.
- Revised conclusion: the difference between the working 4.19 install and the current one
  is the module-mount mechanism (the previous install could overlay /product; KernelSU on
  the 6.18 boot does not, and the meta-overlayfs attempt did not mount /product either -
  P618-046).
- Current state: the panel itself runs 144 Hz (P618-048: active mode 144.00002,
  peak_refresh_rate=144) but the Settings chooser entry is still missing.
- Next step: make a /product overlay work (meta-overlayfs supported flow, or a Magisk-style
  mount in the v6 ROM), then the existing pipa.xml/yingtian.xml edit can take effect.

## P618-051 (meta-overlayfs flow WORKS: /product yingtian.xml overlaid with 144 Hz)

- Continued the documented meta-overlayfs flow: rebuilt the pen module zip with the
  144 Hz service.sh and an added product/etc/device_features/yingtian.xml (with
  <item>144</item> in fpsList), installed it through `ksud` while the metamodule was
  active (metainstall copies content into modules.img with mirrored contexts), rebooted.
- VERIFIED after boot (sys.boot_completed=1):
  - /product/etc/device_features/yingtian.xml now contains <item>144</item> (overlay applied),
  - peak_refresh_rate=144.0, persist.sys.smartpower.limit.max.refresh.rate=144,
  - mActiveSfDisplayMode = DisplayMode id=1 peakRefreshRate=144.00002.
  Owner to confirm the 144 Hz entry in Settings -> Display.
- Bluetooth module (pipa_bt_aidl_gap): cannot be made functional by rewriting. The blocker is
  the missing compiled AIDL IBluetoothHci HAL binary, not module compatibility with 6.18; a
  KSU module can only overlay files. The draft module stays sepolicy-only and its README now
  documents the v6 shim options (AIDL default HAL over the vendor UART, an AIDL-to-HIDL
  proxy, or an APEX downgrade).
- No kernel change, no flash, no data wipe in this entry.

## P618-052 (refresh-rate switching verified; pen-module watchdog removed)

- Owner confirmed the 60/120/144 options appeared in Settings. Switching tested via adb:
  - `cmd display set-user-preferred-display-mode`: applied 60 Hz once (mode id=3), later
    calls for 120/144 did not re-apply; `reset-user-preferred-display-mode` is not
    supported by this build.
  - The settings path the UI uses WORKS: peak_refresh_rate 60 -> mode id=3 (60.000004 Hz),
    120 -> id=0 (120.00001), 144 -> id=1 (144.00002), verified from
    `mActiveSfDisplayMode` after each step.
- The pen module's service.sh pinned 144 Hz every 4 s and would have overridden the
  owner's choice. It was replaced with a neutral version (pen/keyboard init and stylus sync
  only, md5 3d888325abb84715e05e95534ba720a8); effective on the next boot.
- Note: /data/adb/modules is intermittently EACCES in su mount namespaces on this boot;
  the write succeeded via `su -M` after retries.
- No kernel change, no flash, no data wipe in this entry.

## P618-053 (VP9 4.19 vs 6.18 comparison via agent; port scope recorded)

- Agent comparison (OLD=_ref/pipa-419-oss, NEW=pipa-kernel-6.18) of the video decode paths:
  - NEW: mainline Venus (drivers/media/platform/qcom/venus). SM8250 uses HFI 6.X/IRIS2
    (hfi_platform_v6.c), VP9 decode IS advertised (dec_codecs = H264|HEVC|VP8|VP9|MPEG2,
    hfi_platform_v6.c:259-271; VP9 caps :86-111; V4L2_PIX_FMT_VP9 in vdec.c:65-70), dynamic
    device nodes /dev/video0 (dec) and video1 (enc).
  - OLD: downstream Qualcomm msm_vidc in techpack/video (IRIS2), fixed nodes /dev/video32
    (dec), 33 (enc), 34 (cvp) (msm_v4l2_vidc.c:28,481), driver name msm_vidc_driver, and many
    vendor-private V4L2_CID_MPEG_VIDC_* controls that Venus does not implement.
  - Failure point in logcat: the vendor codec2 HAL (libqcodec2_v4l2codec.so) opens
    /dev/video32 unconditionally -> "Failed to query capability" -> "could not find caps for
    c2.qti.vp9.decoder". It never queries Venus' capabilities.
- Assessment: (b) - the vendor userspace HAL expects the downstream msm_vidc ABI. There is no
  VP9 gap in Venus. A port of msm_vidc (techpack/video) from 4.19 to 6.18 is a large driver
  port (V4L2/media/ION/DMA-ABI changes, downstream HFI, firmware interface) and cannot be
  finished or validated in this session; it belongs in the v6 ROM plan.
- Small compat experiment possible later (kernel): fixed minor numbers 32/33 + driver-name
  compat for Venus - but the earlier symlink test (BOOT_LOG:421-434) showed the HAL process
  still never opened a V4L2 node, so this is not expected to be sufficient.
- No kernel change, no flash, no data wipe in this entry.

## P618-054 (software video decode fallback WORKS; YouTube still blocked by audio sink)

- Installed a new KSU module `pipa_sw_video_decode` v1.0 (source in
  resources/ksu-modules/current/pipa_sw_video_decode): its service.sh bind-mounts a codec XML
  without the QTI msm_vidc video decoders over /vendor/etc/media_codecs_c2.xml (chcon
  vendor_configs_file) and restarts the QTI codec2 HAL. Reboot-persistent; rollback = remove
  /data/adb/modules/pipa_sw_video_decode and reboot.
- VERIFIED after reboot: bind mount active (mount: /dev/block/dm-46 on
  /vendor/etc/media_codecs_c2.xml; context u:object_r:vendor_configs_file:s0). Before, every
  c2.qti.* decoder failed with "QC2V4l2Driver: Opening the device: /dev/video32 returned
  failure" and "Failed to get capabilities from component".
- Vanced YouTube 21.35.448 then selected the AOSP software decoder c2.android.vp9.decoder and
  decoded/rendered frames (MediaCodec stats Qin:41 Render:3, 720p/1080p; CCodec output format
  1280x720 video/raw). Previously it picked c2.qti.vp9.decoder and failed with no caps.
- STILL FAILS: playback ends with the "tap to retry" error because ExoPlayer cannot create an
  audio sink - AudioTrack init fails ("Cannot create AudioTrack") as there is no usable audio
  output HAL. Software video decode is fixed, but YouTube playback needs audio.
- Audio root cause re-confirmed this boot: audioserver (Android 17) resolves only the AIDL
  android.hardware.audio.core.IModule/default via VINTF; /vendor provides only HIDL
  audio@6.0::IDevicesFactory/default. On an audioserver restart the vendor audio HAL got
  SIGSEGV and AudioFlinger logged loadHwModule() error -2147483646 for primary/usbv2/r_submix.
  No AIDL audio HAL binary exists anywhere on the device (searched /system, /system_ext,
  /product, /vendor, /odm, /apex).
- Bluetooth: same generation gap - the Android 17 BT stack asks AIDL
  android.hardware.bluetooth.IBluetoothHci/default; the vendor HIDL bluetooth@1.0 HAL is
  SIGKILLed by the BT process and BluetoothSystemServer crashes on enable (dumpsys
  bluetooth_manager: 7 crashes, state OFF).
- ADSP fastrpc still reports "No session available" (drivers/misc/fastrpc.c:1730); the DSP
  session chain (sensors, audio effects/Dolby) tracked since P618-015 remains broken.
- Conclusion for v6: BT, audio and Dolby need the vendor HAL generation updated to AIDL (or
  ported); the Venus/msm_vidc item (P618-053) is separate and only needed for hardware video.
- No kernel change, no flash, no data wipe in this entry.

## P618-055 (Bluetooth ROOT CAUSE FIXED: btpower driver was not linked into vmlinux)

- Owner reported that BT (and video) worked with the 4.19 kernel on the same ROM.
  Investigation found a kernel build gap, not (for BT) a HAL generation gap:
  - drivers/Makefile descended into drivers/bluetooth/ only through
    `obj-$(CONFIG_BT) += bluetooth/` and CONFIG_BT=m. The built-in
    pipa-bluetooth-power driver (CONFIG_PIPA_BT_POWER=y) was therefore never linked
    into vmlinux: no bt_power symbols in /proc/kallsyms, no
    /sys/bus/platform/drivers/bt_power, no /dev/btpower.
  - The vendor BT HAL opens /dev/btpower (string found in
    /vendor/lib64/hw/android.hardware.bluetooth@1.0-impl-qti.so);
    /vendor/etc/selinux/vendor_file_contexts labels /dev/btpower vendor_bt_device and
    /vendor/etc/ueventd.rc sets 0660 bluetooth system - the ROM expected the node.
- FIX (kernel): added `obj-$(CONFIG_PIPA_BT_POWER) += bluetooth/` to drivers/Makefile
  (e6cf20053) and made bt_disable_asd static for the built-in build (-Wmissing-prototypes,
  e2b5e6b80).
- CI 01826602d, Image sha256 db436db46b7b...; repacked with magiskboot keeping the
  KernelSU ramdisk (boot_b_btfix_e2b5e6b80.img sha256 c69a068a...), kernel inside the
  repacked image verified equal to the CI Image, flashed to boot_b only.
- VERIFIED on device: /dev/btpower exists (crw-rw---- bluetooth system), rfkill
  "btpower" registered, `cmd bluetooth_manager enable` -> State: ON,
  "Bluetooth crashed 0 times" (before: crash loop, state OFF).
- Rollback: previous boot_b saved as capture/ksu-patch/boot_b_current.img.
- Pairing/audio streaming still needs a physical test (owner). Audio output is a
  separate issue (P618-054).

## P618-056 (audio HAL crash fixed, deep-buffer PCM opens; SystemUI crash loop fixed; DTB flash rolled back)

- Audio HAL SIGSEGV ROOT CAUSE (tombstone_25, symbolized): the QTI HAL calls
  acdb_init_v2(), which needs the BYTES mixer control "CVD Version". The 6.18
  downstream-voice stack did not provide it, acdb init failed and
  platform_init() called acdb_loader_deallocate_ACDB() with a NULL handle ->
  SIGSEGV in libacdbloader (audio.primary.kona / sound_trigger.primary.kona).
  FIX: added a read-only "CVD Version" bytes control ("0.0") to the pipa
  machine driver (ab2f1f679, CI 085f7eac0, flashed boot_b). VERIFIED: the
  audio HAL no longer crashes; ACDB still logs "Not correctly initialized".
- Second blocker found by kprobe on snd_pcm_hw_params: the HAL opens every
  stream as 2ch/48k/1920 frames/2 periods/S24_3LE, and the q6asm frontend only
  accepted S16_LE/S24_LE, so hw_params failed with EINVAL before any callback.
  FIX: accept S24_3LE in q6asm (979e88ab1, CI 2fd4094ff, flashed boot_b).
  VERIFIED: zero "cannot set hw params" errors afterwards; deep-buffer
  AudioTrack runs and the HAL output thread writes frames.
- Third blocker: the HAL opens fixed PCM ids (low-latency = PCM 9 via
  "MultiMedia5 Mixer", offload = 7/11/12, vi-feedback = 32) but the card only
  had PCM 0/1. Kernel change 5c61a894e extends q6asm to 10 frontends and
  orders the dai links so index 9 is MultiMedia5. The DTB deployment failed:
  the device DTB comes from vendor_boot (header v3, dtb at 4096), and flashing
  vendor_boot_b with the rebuilt DTB caused a MI-logo boot loop. Rolled back
  from vendor_boot_b_backup.img (md5 841e026252abc6381370387b74dc3007); the
  device boots again. The dtb_size=0 vendor_boot noted in P618-015 is gone:
  the current base DTB is a full pipa DTB from this tree.
- No panic log survived the failed boot: /sys/fs/pstore only holds the
  recovery-session console log (console-ramoops-0, corrupted text), so the
  boot-loop reason (DTB merge vs kernel panic) is UNPROVEN. Next attempt must
  read pstore before booting recovery.
- Speaker path: the stock vendor mixer paths use "TERT_MI2S_RX Audio Mixer"
  while the 6.18 card exposes "TERTIARY_TDM_RX_0 Audio Mixer"; the four AW88261
  amps are configured as channels 0..3 (4-slot TDM). A temporary bind mount of
  mixer_paths.xml with the TDM names was tested live (not persistent).
- SystemUI crash loop (MiPalette): java.lang.Error "MiPalette unavailable on
  debug/root build" in miui.systemui.dynamicisland, every ~4 s. ro.debuggable
  is 1 on this port. Setting ro.debuggable=0 stopped it; a KSU module
  `pipa_debuggable_fix` (resetprop at post-fs-data) is installed and VERIFIED
  after reboot (ro.debuggable=0, SystemUI stable).
- Sensors/rotation: no accelerometer as IIO device (IIO = PMIC ADC + thermal
  only); sensors come from SSC over fastrpc, which still fails with
  "No session available". dumpsys sensorservice: "No Sensors on the device".


## P618-057 (4.19 comparison: sensors/audio reality check; DTB route for FE PCMs abandoned)

- Reference check: mengguizzz_boot.img is NOT the 4.19 kernel - its kernel string is
  "Linux version 6.12.119-android16-...". The only real 4.19 kernel in the workspace is the
  stock pipa firmware boot.img (pipa_global_images_OS2.0.16, HyperOS 2 / Android 14 base).
- 4.19 stock kernel strings (extracted via magiskboot on device) contain BOTH
  "TERT_MI2S_RX Audio Mixer" and "TERTIARY_TDM_RX_0" plus the aw88261 driver, i.e. the
  vendor HAL's MI2S mixer name is the stock routing name; our 6.18 card exposes the TDM
  widget instead.
- Sensors: /sys/bus/iio only has PMIC ADC and thermal channels - no accelerometer. Sensor
  data comes from SSC over fastrpc; fastrpc.c:1730 "No session available" means no free,
  valid session in fastrpc_session_alloc(). dumpsys sensorservice: "No Sensors on the
  device". auto-rotate is enabled in settings, so rotation cannot work without SSC.
- Audio path tracing (kprobes on q6afe_port_start, q6adm_matrix_map, q6tdm_hw_params,
  q6asm_dai_hw_params, pipa_hw_params):
  - Vanced Music offline playback: NOTHING reaches the audio HAL (0 events) - the 0:00
    failure is app/media-framework level, not kernel.
  - YouTube video (deep buffer, AudioTrack started, amplitude 16115): HAL writes frames,
    but the speaker backend/amp start is still unproven.
- FE PCM expansion: the DTS change is correct in principle (downstream kona: PCM 9 =
  MultiMedia5, PCM 7 = MultiMedia4), but the DTB lives in vendor_boot and flashing it
  boot-loops the device. Retried with MAX_SESSIONS=16 and the corrected order (9b73473fc,
  CI 8e5c7b37f), looped again; vendor_boot_b restored from backup and verified
  (first MiB md5 a968edbb754f08f9665f08011958b846). The panic log cannot be captured
  because recovery/boot overwrite ramoops; the reason is UNPROVEN.
- Planned replacement for the DTB route (not done yet): register all q6asm FE DAIs from the
  driver regardless of DT children, set use_dai_pcm_id on the q6asm component so PCM
  numbers come from dai_link->id instead of link order, use cpu_dai->driver->id in
  q6routing, and append the extra FE links in pipa.c. That needs no DTB update.


## P618-058 (SLPI/SSC bring-up: SLPI boots at startup, /dev/sdsprpc-smd exists)

Kernel: 5569ef5f7 (boot_* shim + firmware path), eb1290355 (SDSP compat node, 2 sessions
per cb default), 6d1517025 (GETINFO accepts every domain). CI Images verified by sha256
against ci-output SHA256SUMS and against the kernel inside the flashed boot image.

- Root cause of "SLPI dead": init.vendor.sensors.rc writes /sys/kernel/boot_slpi/boot on
  stock, but the 6.18 port had no such node, and the firmware search path was
  /vendor/firmware only while slpi.mdt lives in /vendor/firmware_mnt/image.
  pipa-ssr-compat now creates /sys/kernel/boot_{adsp,cdsp,slpi}/{boot,ssr}; boot votes are
  queued to a kworker with bounded retries. Verified: all three DSPs are "running" after a
  cold boot; 5c00000 glink-edge children (incl. fastrpcglink-apps-dsp) are present.
- SELinux: the kernel domain is denied capability dac_override/dac_read_search and search
  on firmware dirs, so the firmware load failed with -EACCES even from a kworker.
  KSU module pipa_slpi_bringup ships the allows; note ksud's policy patcher does NOT
  expand "self" (allow kernel kernel ... works, allow kernel self ... does not).
- fastrpc: /dev/sdsprpc-smd is now registered for SDSP (label vendor_dsp_device comes from
  the ROM's own file_contexts/ueventd.rc). GETINFO previously returned -EINVAL for domain 2,
  which made sscrpcd fail with "failed to setup fastrpc session in kernel".
- Still failing: sscrpcd (domain 2) gets past GETINFO but remote_handle_open for
  adsp_default_listener fails (0x200, errno Success) - next item is the listener invoke /
  PD attach path (see the ranked experiments in COCO_ROM_V6_FIX_PLAN.md).

## P618-059 (SSC attach trace: sensorspd static PD on SLPI rejects attach)

Kernel state: 6d1517025 + pipa_slpi_bringup module. SLPI runs at boot, /dev/sdsprpc-smd
exists (vendor_dsp_device), sscrpcd reaches domain 2 past GETINFO.

- sscrpcd (sensorspd instance, pid 438) opens "createstaticpd:sensorspd" on domain 2
  (SLPI/SDSP), i.e. the sensor PD is on SLPI, not ADSP.
- kprobe fastrpc_internal_invoke during retries: calls are kernel=1
  handle=1 (FASTRPC_INIT_HANDLE) sc=0x10000 (RMID_INIT_ATTACH, in=1) and sc=0x1010000
  (utilities get-info, in=1 out=1).
- The ATTACH invoke returns 0x8000041a from the DSP (AEE-encoded remote error) for one
  sscrpcd instance, -1 for the other; vendor lib reports "Error 0x200: apps_dev_init
  failed for domain 2" and restarts every 25 ms. The DSP rejects the attach, it is not
  a kernel-side errno.
- 4.19 semantics: adsprpc registered PDR clients (servloc "sensors_pdr_sdsprpc" ->
  SLPI_SENSORPD_NAME) and only allowed the PD attach after the service-locator said the
  PD is up; it also assigned a 12 MiB remote heap to DSP VMIDs 22/37 for create_static.
- Good news: the 6.18 tree already carries the mainline PDR stack (pdr_interface.c,
  qcom_pdr_msg.c, qcom_pd_mapper.c). Missing: fastrpc as a PDR client gating attach,
  plus the reserved-heap/vmids assignment. Next session: wire those before more
  userspace-side guesses.

## P618-060 (PDR lookup wired; locator does not list the sensor PD yet)

Kernel: f229b084e (PDR clients for msm/adsp/sensor_pd + msm/slpi/sensor_pd), 48876950d
(bounded 2 s retry because pdr_add_lookup is -ENXIO until the SERVREG locator is up).

- The lookup at probe (13 s, SLPI already up) and a forced re-probe at 107 s both end in
  pdr_locate_service -ENXIO: the locator answers but its domain list has no entry matching
  the requested service path. pdr_notify_lookup_failure() silently keeps the entry for
  -ENXIO, so the state callback never fires and the PD state is still unknown.
- Argument order matters: pdr_locate_service sends pds->service_name as the locator query
  and matches returned entries against pds->service_path. We pass
  pdr_add_lookup(pdr, "msm/slpi/sensor_pd", "tms/servreg"); the SERVREG model suggests the
  service is "tms/servreg" and the domain is "msm/slpi/sensor_pd", i.e. the arguments may
  be swapped. Unverified - next build should try the swap.
- vendor.pd_mapper is a userspace daemon (/vendor/bin/pd-mapper, class core) on this ROM,
  not the kernel qcom_pd_mapper. Its domain registry (JSON) could not be located on any
  readable mount, so the exact service/domain strings are still unconfirmed.
- sscrpcd (createstaticpd:sensorspd, domain 2) keeps failing: kernel-side invoke returns
  the DSP error 0x8000041a (or -1), the vendor lib prints "Error 0x200: apps_dev_init
  failed for domain 2". Not yet known whether this is only the PD-not-up attach or also
  the missing reserved heap/vmids.

## P618-061 (PDR order fix confirms the SLPI sensor PD is UP; attach still rejected)

Kernel: b496b0b0e (service/domain argument order), 061792799 (secure SDSP node).

- With pdr_add_lookup(pdr, "tms/servreg", "msm/slpi/sensor_pd") the locator matches:
  callback reports msm/slpi/sensor_pd state 0x1fffffff (UP) at 11 s, indication
  trans-id 1. The earlier -ENXIO was purely the swapped arguments.
- /dev/sdsprpc-smd-secure is now registered too (061792799), but ueventd has no rule
  for it: it is root-only 0600 with the default `device` label, so the vendor daemon
  cannot use it. Stock file_contexts only labels the non-secure node.
- sscrpcd (createstaticpd:sensorspd) still fails identically: attach invoke to
  msm/slpi/sensor_pd returns 0x8000041a / -1 even with the PD UP, so PD state alone
  does not explain the DSP rejection. The 4.19 source required the attach on the
  SECURE minor and used handle 1 (PROCESS_GROUP) + sc 0x10000 with kernel mode - the
  handle/sc match our trace, the secure-minor aspect is still unproven.
- Open items for the next session: secure SDSP node permissions/label (KSU overlay of
  ueventd.rc/file_contexts or a post-fs-data chmod/chcon), DSP-side attach semantics,
  and the reserved heap/vmids for create_static.

## P618-062 (negative: secure-node permissions are not the attach blocker)

- Runtime chmod/chown/chcon of /dev/sdsprpc-smd-secure (0660 system system,
  vendor_dsp_device) plus /dev/subsys_{adsp,cdsp,slpi} (0660 system system) changed nothing:
  sscrpcd keeps failing at the same attach with the same 0x200 error, and libsdsprpc.so
  only references /dev/sdsprpc-smd (no -secure string), so the sensor daemon never opens
  the secure node.
- PDR: only msm/slpi/sensor_pd reports UP. msm/adsp/sensor_pd is still not published by
  the locator (its lookup never yields a state line), so the ADSP sensor PD is not
  running at boot on this ROM/kernel.

## P618-063 (negative: client_id for compat kernel invokes is not the attach blocker)

- fastrpc_invoke_send() zeroes msg->client_id for kernel invokes; 4.19 always sent the
  opener's id. Preserved it for compat-node users (a15bf17b8). Result: sscrpcd still fails
  with the same DSP error (0x200/0x8000041a), so this wire difference is not the cause.
- Attach on msm/slpi/sensor_pd (PD UP) returns either -1 or 0x8000041a as the DSP rsp
  retval, i.e. the SLPI firmware itself refuses the vendor attach. Next suspects: the
  reserved heap/vmids for create_static and the DSP-side PD internal state; heap-less
  create_static already falls back to fastrpc_buf_alloc() in this tree.

## P618-064 (vendor ABI binds the DSP domain per file: GETINFO rebind; release payload is tgid)

Kernel: domain rebind in fastrpc_compat_getinfo + tgid release payload (this commit).
Evidence from the live tablet (Elaina 6.18 build) with tracefs kprobes and /proc fd sampling.

- KEY FINDING: the vendor sensor daemons do not use /dev/sdsprpc-smd. Sampling
  /proc/{439,909,1166,1167}/fd shows sscrpcd (439 "createstaticpd:sensorspd", 909
  "attachguestos") and both adsprpcd instances open /dev/adsprpc-smd-secure - libadsprpc
  tries its one SECURE_DEVICE name first for every non-CDSP domain. The downstream ABI is
  a single device node; the 4.19 driver selects the DSP in GETINFO
  (adsprpc.c:4185-4226, fl->cid = *info). The compat GETINFO validated the domain and
  dropped it, so all sensor traffic went to ADSP:
  - attach pd=0 -> AEE_EALREADY (0x8000041a)
  - attach pd=2 -> -1 (no ADSP sensor PD; msm/adsp/sensor_pd is not published)
  The msm/slpi/sensor_pd PDR work of P618-060/061 was never consulted by the failing
  attaches.
- Error decoding: 0x8000041a = AEE_EALREADY (AEEStdErr.h: DSP_AEE_EOFFSET 0x80000400 +
  0x1a "Operation is already in progress"), not a "no such process" error.
- FIX: fastrpc_compat_getinfo() rebinds the file to the requested domain's channel
  (fastrpc_compat_set_domain): a session is taken on the target channel, fl is moved off
  the old channel's user list, the old session is released, and the switch is only
  accepted while no invokes are pending. A domain->channel registry is filled at rpmsg
  probe/remove. GETINFO still reports SMMU enabled (1).
- SECOND FIX: the PROCESS_GROUP release invoke sent the fastrpc session id while attach
  sends the caller tgid. Downstream release sends fl->tgid (adsprpc.c:2989-2994), so a
  failed attach followed by close never removed the DSP process group (hence the
  persistent AEE_EALREADY). Both now send the caller tgid.
- Still open: the 4.19 remote-heap/vmid DT config (qcom,adsp-remoteheap-vmid = <22 37>,
  adsp_region 12 MiB, sdsp_region 8 MiB) is absent in the 6.18 DT; create_static uses the
  compat heap fallback. Next test after flashing: does sscrpcd get past apps_dev_init on
  SLPI, and which error does create_static return.
- RESULT (flashed 73754eefe): the PD attach is no longer the blocker. INIT_ATTACH on the
  rebinded fds returns 0 for all three daemons (sscrpcd 441 sensorspd, sscrpcd 919
  attachguestos, adsprpcd 1258); the old AEE_EALREADY / -1 are gone. The daemon then opens
  module handles and fails with 0x80000434 = AEE_EINVALIDPROCESS on every user-mode
  invoke (handle 0/3/4/5, e.g. adsp_listener_init2). Cause: the header pid field carried
  fl->client_id (the session id) for non-kernel invokes, while the downstream DSP looks
  the process group up by the tgid that attach used. Fixed next: compat non-kernel
  invokes send the caller tgid, kernel invokes send 0 (adsprpc.c:2167-2172).
- RESULT 2 (flashed 03ef0bbeb): the header tgid alone is not enough - user invokes
  still return AEE_EINVALIDPROCESS. The session-id key is also in the create,
  create_static, mmap, munmap, mem_map and mem_unmap payloads (inbuf.client_id,
  req_msg.client_id), so the DSP registered the process group under the session id
  while attach used the tgid. create_static itself now succeeds (ret 0). Next fix: all
  compat payloads use the caller tgid via fastrpc_pgid(); kernel invokes keep header
  pid 0.

## P618-065 (sensor orientation CONFIRMED; audio port research and driver-side FE expansion)

- Sensor orientation is confirmed working by the owner on the 03ef0bbeb build:
  sensorservice lists bmi3x0 Accelerometer (Non-wakeup) active with recent events,
  accelerometer_rotation = 1. The remaining AEE_EINVALIDPROCESS invokes belong to the
  adsprpcd / attachguestos listeners, not to the accelerometer path. The full payload
  tgid fix (48257d1b2, ci-output 3c434910e) was built but not flashed at confirmation
  time.
- Audio research (agents over the 4.19 OSS drop, the vendor .ko modules, the live DT
  dump and the resources folder):
  - The 4.19 audio source is NOT in the OSS drop (no techpack/audio, no bolero/wcd938x/
    aw882xx). The shipping stack exists only as vendor modules (audio_q6, audio_afe,
    audio_machine_kona, audio_aw882xx, ...) in official_vendor/lib/modules. The 6.18
    tree already has q6core/q6afe/q6asm/q6adm/q6routing, the pipa machine driver,
    WCD938x over SoundWire, RX/TX/VA macros and 4x AW88261.
  - The live DTB sound node has only mm1/mm2 FE links (the 10-FE DTS edits were never
    deployable because the DTB lives in vendor_boot). The vendor HAL opens fixed PCM
    ids from audio_platform_info.xml: PCM 9 = MultiMedia5 (low latency), PCM 7 =
    MultiMedia4 (offload), so the HAL cannot open its normal streams.
  - Fix (no DTB): q6asm registers all ten FE DAIs whether or not DT lists them, and
    pipa.c now rebuilds the link list - frontends first in kona order (MM1, MM2, MM6,
    MM7, MM3, MM8, MM9, MM4, MM10, MM5 -> PCM 0..9), missing links synthesized from
    the existing FE link, backends after them.
  - Dolby: no Dolby-named KSU module exists in resources. The audio modules there are
    pipa_audio_effects_trim (drops the effect that crashes com.miui.misound; it cannot
    restore sound) and the A2DP policy bridge zip, which port_vendor/build.prop:397
    itself labels the "user-validated Dolby BT fix". The Dolby stack itself is in the
    vendor partition: DMS 2.0 HIDL service, libdlbdsservice/libdapparamstorage,
    soundfx libhwdap/libswdap/libmisoundfx, dax-default.xml, and the ADSP
    capi_v2_dap_cpdp.so plus MiSound resource images. Kernel dependencies are the
    audio PD fastrpc chain (now working) and the q6/APR path.

## P618-066 (audio frontends live; speaker crackle and TDM slot-map bug)

- Flashed 04f45a945 (driver-side FE expansion): /proc/asound/pcm now lists
  00-00..00-09 exactly in the kona order (PCM 9 = MultiMedia5, PCM 7 =
  MultiMedia4). The card registers without DTB changes.
- Owner reports the speaker now plays but the sound is crackling and far too
  loud. The AW88261 amps default to 0 dB (AW88261_VOL_DEFAULT_VALUE = 0) and
  the vendor amp controls the HAL sets do not exist in the upstream driver;
  SPK0-3 PCM Playback Volume was set to 200 (~25 dB down) with tinymix for
  immediate relief.
- TDM slot-map bug found: q6afe takes TDM SLOT INDICES in its channel map
  (q6afe-dai.c q6tdm_set_channel_map stores ch_mapping[i] = slot[i]), but
  pipa_hw_params passed {0, 4} as if they were byte offsets. Slot 4 does not
  exist in the four-slot frame. Fixed to {0, 1} (two channels in slots 0/1).
- Still open: the four amps have awinic,audio-channel 0..3 in DT, but the
  upstream aw88261 driver only stores the value and never programs the RX
  slot (the vendor aw882xx driver did). The vendor mixer paths also set
  TERT_TDM_RX_0 Channels/Format/SampleRate names that 6.18 exposes as
  TERTIARY_TDM_RX_0 (routing names do match). Details in AUDIO_PORT_PLAN.md.

## P618-067 (AFE port 0x9020 start rejected: ADSP_EBADPARM from TDM ctrl fields)

- After the TDM channel-map fix the speaker path fails earlier: the HAL logs
  `pcm_open_prepare_helper: pcm_prepare returned -1` and the kernel logs
  `AFE enable for port 0x9020 failed -22` / `cmd = 0x100ef returned error = 0x2`
  / `ASoC error (-22): at snd_soc_dai_prepare() on TERTIARY_TDM_RX_0`. So the
  ADSP firmware itself rejects the AFE TDM port start.
- Diff against the 4.19 q6afe: the 4.19 driver never set ctrl_data_out_enable,
  ctrl_invert_sync_pulse or ctrl_sync_data_delay (they stay 0), while 6.18
  forwards qcom,tdm-data-out/invert-sync/data-delay from DT (1/1 here).
  q6tdm_hw_params no longer forwards them, matching the firmware's expected
  payload, and logs the TDM config (rate, channels, width, slots, mask) for the
  next capture.

## P618-071 (speaker TDM port starts; slot mapping unsupported; crackle remains)

- Kprobe on q6afe_port_set_param_v2 showed the real split: the TDM config
  (0x1029d, module 0x1020c, 36 bytes) is ACCEPTED, and the port slot mapping
  param (0x10297, module 0x1028a, 28 bytes) is what the firmware rejects with
  ADSP_EBADPARM. Payload was ver=1 ch=2 bw=24 align=0 map={0,1,0xffff...}.
- Tried live through module params: zero-padded map, bit width 32, data
  align 1, data format 1, 2 slots, 4 channels/mask 0xf - all still rejected.
  With the parameter skipped the port starts and sound is audible, so this
  firmware simply does not accept slot mapping on TDM RX. skip_scfg now
  defaults to true in the driver; the TDM slot mask still carries the
  channel layout (identity for slots 0/1).
- Stock DT facts recovered from the official vendor_boot DTB and dtbo
  overlays: the amps are 4x awinic,aw882xx_smartpa at 0x34..0x37 with
  aw-rx-port-id = 0x9020, aw-tx-port-id = 0x9021 and sound-channel 0..3;
  the stock DTB has no TDM sync properties and the 4.19 q6afe never set the
  TDM ctrl fields, so those DT values in the port came from this port.
- Remaining: the speaker output crackles. Candidate causes: 24-bit data in
  32-bit TDM slots vs the amp ACF profile expectation, the upstream aw88261
  driver never programming awinic,audio-channel (vendor driver did), or amp
  gain at 0 dB clipping.

## P618-072 (speaker static root cause: amps latch 4 slots, AFE fed 2; amp ACF decoded)

- The stock ACF (aw882xx_acf.bin, parsed offline from the aw88395 container)
  shows per-amp I2SCTRL2 = 0x3000/0x3111/0x3222/0x3333, i.e. SLOT_NUM = TDM4S
  and RXL = RXR = the amp's own awinic,audio-channel (0..3).  I2SCTRL1 =
  0x34e8/0x38e8: Philips mode, I2SFS = 32 bits, I2SBCK = 64FS, I2SSR = 48 kHz.
  So the amps always expected four filled slots.  With only two active AFE
  channels the amps on slots 2/3 read empty/garbage data - the CRT-style
  static.  Feeding four channels (tdm_channels=4, tdm_rx_mask=0xf) made the
  beep clean.
- The upstream aw88261 DAI had no hw_params/set_fmt/set_tdm_slot at all, so
  the ACF values were never adapted to the stream.  Ported the upstream
  syspll configuration and DAI ops (upstream has a May 2026 series by Val
  Packett that adds exactly this, validated on xiaomi-pipa), each amp is
  latched on its DT channel wrapped onto the active slots, and the volume
  mapping now matches upstream with a -45 dB default instead of 0 dB.

## P618-073 (HAL frontend is S24_3LE and must stay advertised)

- Kprobe + logging showed the vendor HAL opens the playback FE as
  S24_3LE (fmt=32, frame_bits=48, 2ch).  Removing S24_3LE from the
  q6asm playback FE formats made the HAL fail every pcm open
  ("cannot set hw params: Invalid argument") and the speaker went
  completely silent, so the HAL does not fall back to another format.
  The removal was reverted; the DSP plays packed 24-bit data (a 4ch
  S24_3LE tone played 3 of 4 channels fine).

## P618-074 (match the stock TDM port: 4 slots/4 ch, 32-bit slots, invert+delay)

- Stock live DT for TERT TDM: sync-src 1, invert-sync 1, data-delay 1,
  data-align empty, tdm-max-slots 4.  The stock speaker mixer path
  (mixer_paths_overlay_static.xml) sets TERT_TDM_RX_0 Channels=Four,
  Format=S32_LE, SampleRate=KHZ_48, and kona_tdm_snd_hw_params used
  4 slots x 32 bits with mask 0xf.
- q6tdm_hw_params now forwards invert-sync/data-delay (knobs
  tdm_invert_sync/tdm_data_delay, default from DT = 1/1) and the AFE bit
  width defaults to 32.  The backend PCM/COPP stays S24_LE: a 32-bit
  backend PCM is rejected by the ADM (DSP error 1/2), the S32_LE stock
  control is the AFE port format, not the COPP.
- With this configuration (4 slots, mask 0xf, 4 channels, bit width 32,
  invert 1, delay 1, amp I2SFS 32) the four-tone test is clean.

## P618-075 (24-bit packed PCM: mainline ASM media format V2 has no sample word size; 4.19 used V4/V5)

- Continues the recovered session "Porting 4.19 audio/Dolby to 6.18 kernel"
  (ses_d7346e5a5ffeZTvgk1kzlU8fMM).  Read-only research turn: no partition
  was written and the tablet was only inspected.
- The 24-bit packed frontend is the remaining difference against 4.19.  The
  HAL always opens the FE as S24_3LE (3-byte packed, 2ch: kprobe shows
  fmt=32, frame_bits=48, bits=24) because it maps
  AUDIO_FORMAT_PCM_24_BIT_PACKED to that ALSA format.  Advertising S32_LE
  (f96875ba6) and writing speaker bit_width=32 into
  /vendor/etc/audio_platform_info_intcodec.xml did NOT change that: the HAL
  still opened S24_3LE on the running build, so the last "SAME CRACKLING"
  test never exercised S32_LE at the FE.
- 4.19 reference (techpack msm-pcm-q6-v2.c from a public 4.19 QTI audio tree,
  matching the symbols in this device's audio_q6.ko which exports
  q6asm_media_format_block_multi_ch_pcm_v4/v5 and
  q6asm_enc_cfg_blk_pcm_format_support_v4/v5):
  * FE advertises S16_LE | S24_LE | S24_3LE | S32_LE.
  * prepare derives BOTH bits_per_sample and sample_word_size:
    S32 32/32, S24_LE 24/32, S24_3LE 24/24, S16 16/16.
  * it calls q6asm_open_write_v5/v4 and
    q6asm_media_format_block_multi_ch_pcm_v5/v4(..., bits_per_sample,
    sample_word_size, ASM_LITTLE_ENDIAN, DEFAULT_QF), choosing V5 when the
    ADSP ASM AVCS api version is >= ADSP_ASM_API_VERSION_V2.
- 6.18 mainline (our tree): q6asm.c only implements
  ASM_MEDIA_FMT_MULTI_CHANNEL_PCM_V2 (0x10DA5).  q6asm-dai maps S24_3LE to
  bits=24 and calls the V2 media format block, which has no word-size field,
  so the DSP defaults to a 32-bit word and consumes each packed 3-byte sample
  as 4 bytes.  That is exactly the 4/3 speed measured in the lost session
  (30 s S24_3LE file consumed in 22.6 s) and explains the buzz/"CRT no
  signal" noise; S16 (word 16 == bits 16) was unaffected, which is why the
  4-channel S16 tone test was clean.
- Upstream has the same conclusion and fix (Srinivas Kandagatla, 2026-11-26,
  6-patch series): V2 has no sample_word_size, the DSP assumes 32-bit words
  and expects 24-bit samples MSB-justified, so switch to V4/V5 (0x1320C /
  0x13222) carrying sample_word_size, mode 0 for default Q factors.
- Planned port (next build): add the V4 and V5 media-format and enc-cfg
  structs, choose V5 when ac->q6asm->ainfo.api_version >= 2 else V4, store
  sample_word_size in the rtd from params_format, pass it to the playback
  media format and capture enc cfg blocks, and set the open_write dec_fmt_id
  / open_read enc_cfg_id to the same V4/V5 ids.  Keep S24_3LE advertised -
  removing it makes the HAL fail every PCM open.
- Secondary gaps noted while comparing: the 6.18 capture FE does not
  advertise S24_3LE (4.19 did), the stereo-into-4-slot-TDM case once wedged
  the tablet (not yet root-caused), and the COPP stays S24_LE while the stock
  AFE format was S32_LE (ADM rejected a 32-bit COPP here).

## P618-076 (24-bit packed word size carried to the DSP: speaker audio clean)

- Fix built on 5c1f25da7 ("ASoC: q6asm: carry sample word size in PCM media
  format V4/V5") and flashed to boot_b (CI Image
  992c7e55230e6fad1c642090ac19f2b070f66ad2de33829488b5740c72d2c3e8).
- q6asm now sends ASM_MEDIA_FMT_MULTI_CHANNEL_PCM_V4 (0x1320C) or V5
  (0x13222) for linear PCM, chosen by ac->q6asm->ainfo.api_version >= 2,
  for both the stream-open dec/enc format id and the media-format/enc-cfg
  blocks, and the payload carries sample_word_size (S16 16, S24_LE 32,
  S24_3LE 24, S32 32) threaded from q6asm-dai hw_params.
- Verified with the same 30 s files used for the P618-075 diagnosis:
  long-s16 30.1 s and long-s243le 30.1 s for 30 s of audio.  Before the fix
  S24_3LE was consumed in 22.6 s (4/3 faster, 32-bit word assumption).
- User confirmed the speaker sounds correct after the flash.

## P618-077 (Dolby: HW DAP needs the DSP calibration path; SW DAP loads but stays bypassed)

- Speaker loudness: the aw88261 driver defaulted to -22.5 dB
  (AW88261_CTL_DEFAULT_VOL = half of max).  The vendor ACF Music profile
  runs at SYSCTRL2=0x11 (~-2 dB), so the default was raised to ~-2.25 dB
  (e3dfeecf6) after the user confirmed the louder level.
- User confirms that on 4.19 Dolby only worked after the KSU module
  Pipa_Primary_A2DP_DSP_Policy_Bridge_v1_1 (by mengguizzz).  Inspected it:
  it bind-mounts a patched audio_policy_configuration.xml with pipa A2DP
  ports/routes (44.1/48 kHz) and sets A2DP-offload props - a Bluetooth
  offload policy bridge, not a speaker-path change.
- Architecture on this ROM: AudioFlinger loads DAP_offload from
  libhwdap.so (103 KB, flags "hardware acceleration: tunneled"); the DSP
  does the DAP math.  The ADSP COPP needs the Dolby topology and ACDB
  calibration, which the 4.19 techpack sent via msm-dolby-dap-config and
  ADM PP params.  Mainline q6adm has no ACDB/PP-params path at all, so the
  HW DAP cannot be made audible on this kernel without a substantial
  calibration/topology port (the PICO 4 q6calibration driver is the known
  model for that).
- Software DAP experiment (runtime bind mount only, no persistent
  change): the ROM ships the full SW DAP (libswdap.so, 2 MB, Dap2Process /
  processQmf / hfra / dvlim) whose UUID is 6AB06DA4-C516-4611-8166-452799218539,
  while libhwdap implements 9D4921DA-8225-4F29-AEFA-39537A04BCAA and
  libswgamedap the DAP_game UUID.  A proxy effect (proxy uuid 9d4921da,
  libhw=hwdap, libsw=swdap) loads, the SW DAP receives 62 DAX parameters
  from the DMS service and processes buffers (~5 ms per 20 ms buffer), but
  its pregain is driven to -2080 ("Bypass effect processing with extremely
  small pregain") and toggling Dolby/Xiaomi Sound/EQ in the MiSound app
  produced no audible change.  The 9d4921da entry also has to exist for the
  framework, and the HyperOS app was built for the tunneled HW DAP.
- MiSound (Dirac, libmisoundfx, 5b8e36a5-144a-4c38-b1d7-0002a5d5c51b)
  likewise sends ACDB-style calibration to the DSP (topology/module/param
  ids), so the DSP-tuned MiSound cannot work on mainline either -
  matching menguizzz's assessment.  Neither engine is a kernel-only fix:
  HW DAP/MiOS need the DSP calibration port, SW DAP needs framework/app
  integration.

## P618-078 (calibration port: HAL cal traffic captured; matching keys identified)

- On 6125c5121 (q6cal with mem_handle/mismatch logging) the vendor HAL opens
  /dev/msm_audio_cal (fd on the 32-bit HAL process) and drives the AUDIO_*
  ioctls: ALLOCATE (cmd 200) for many cal types at 13 s, then SET (203) with
  the payload memory handle and cal_size, e.g.
  cal_type 11 mem=21 cal_size=4624, cal_type 9 (topology) topo id only,
  cal_type 16 mem=27 cal_size=19508, cal_type 12 cal_size=0.
- ADM cal blocks stored by the HAL carry real routing keys while the
  mainline ADM open only knows path/sample rate:
  topology blk(p=0 a=69937 acdb=10011 sr=0 topo=0x1000a100) and
  blk(p=1 a=69938 acdb=102 sr=0 topo=0x10010315);
  audproc blk(p=0 a=69937 acdb=10011 sr=48000 size=4624) and
  blk(p=1 a=69938 acdb=102 sr=8000 size=1132);
  ctx at open: p=0 a=0 acdb=0 sr=48000.
- c73b68d85 treats app_type/acdb_id 0 in the open context as wildcards,
  ignores sample_rate 0 on topology blocks, and only marks a block stale
  when the DSP send succeeded.  This should select the speaker topology
  0x1000a100 and the 4624-byte audproc block for the TERT TDM RX COPP.
- Known open risks: ADM_CMD_SET_PP_PARAMS_V5 is sent in-band (4.19 used the
  memory-map path for large blocks), and custom COPP topologies may also
  need ADM_CMD_ADD_TOPOLOGIES if the ADSP firmware does not know them.
- Also observed: the ROM's pipa-dolby-hal-bridge service can stay stuck in
  its device_provisioned wait loop (SELinux enforcing), leaving
  IDms/default unregistered and com.miui.misound crashing with
  "DolbyAudioEffect: set/get parameter error" when Sound settings opens.

## P618-079 (custom ADM topology must be added before the COPP open)

- Flashed c73b68d85: the topology cal now matched
  (topology cal: ret=0 topology=0x1000a100 arg=0x10312), but the DSP rejected
  the COPP device open with error[3]/error[2] on every retry and the speaker
  went completely silent.  Reverted boot_b to the 6125c5121 image; sound is
  back (user confirmed).
- Cause: a custom COPP topology (0x1000a100 = MiSound, 0x10010315) must be
  defined in the ADSP first.  4.19 q6adm does that with
  ADM_CMD_ADD_TOPOLOGIES (send_adm_custom_topology) using an out-of-band
  payload (mem_map_handle + physical address), fed by the custom topology
  cal block.
- The payload exists on this ROM: at boot the HAL sets
  CORE_CUSTOM_TOPOLOGIES_CAL_TYPE (39) with a 5556-byte payload
  (mem handle 37), plus ADM_CUST_TOPOLOGY (10), ASM_CUST_TOPOLOGY (14),
  AFE_CUST_TOPOLOGY (24), ASM_TOPOLOGY (13), AFE_TOPOLOGY (23) and a
  19508-byte AFE_COMMON_RX (16) block.  Our q6cal receives them but nothing
  consumes type 39 yet.
- Cal type numbers confirmed from the uapi enum: 9 ADM_TOPOLOGY,
  10 ADM_CUST_TOPOLOGY, 11 ADM_AUDPROC, 12 ADM_AUDVOL, 13 ASM_TOPOLOGY,
  14 ASM_CUST_TOPOLOGY, 15 ASM_AUDSTRM, 16 AFE_COMMON_RX, 21 AFE_HW_DELAY,
  23 AFE_TOPOLOGY, 24 AFE_CUST_TOPOLOGY, 39 CORE_CUSTOM_TOPOLOGIES,
  40 ADM_RTAC_AUDVOL.
- Next: register type 39 in q6adm, map its buffer into ADSP space
  (ADM_CMD_MEMORY_MAP_REGIONS, same physical-address model q6asm uses for
  its PCM buffers), send ADM_CMD_ADD_TOPOLOGIES, then open the COPP with
  the cal topology.  A failed cal-topology open must always retry with the
  original topology so sound cannot be lost again.
- The in-band vs memory-map question for ADM_CMD_SET_PP_PARAMS_V5 remains;
  4.19 maps the 4624-byte audproc block as well.

  Starting the DMS service manually restores the app.  A durable fix is
  pending.

## P618-080 (ADM_CMD_ADD_TOPOLOGIES wedges the ADSP; send path removed)

- On 64ced27d5 the ADM shared memory map succeeded
  (map rsp payload[0]=0xb10083b8, earlier 0xb0f70a48) but
  ADM_CMD_ADD_TOPOLOGIES never produced any ADM response (1 s timeout,
  ret=-110).  The speaker then went silent even though the COPP was opened
  with the default topology 0x10312, and video playback became very slow,
  so the ADD command itself wedges the ADSP; it is not a topology-selection
  problem.
- Reverted boot_b to the 6125c5121 image (sound confirmed back) and
  removed the map/ADD path (a309a19ff).  The topology cal is now logged
  only and never applied.  q6cal still captures ADM topology/audproc
  blocks and the ADM response logging remains for future work.
- No known path from mainline to load the MiSound/Dolby custom topology:
  the ADSP silently ignores ADD_TOPOLOGIES with a valid mapped payload
  address.  Further HW DAP work needs a different approach or the
  userspace SW DAP route.
- Video observations from the same session (SM8250 Venus):
  debug.stagefright.ccodec is already 4 on this ROM.  Rim_K - Azul.mp4 is
  AV1 and runs on c2.android.av1-dav1d.decoder (software, drops frames);
  the Venus driver has no AV1 support.  NewPipe 4K VP9 runs on
  c2.android.vp9.decoder with ~150 of 196 frames dropped; service list only
  shows android.hardware.media.c2.IComponentStore/software, so the
  hardware VP9 decoder is not being offered to the framework.

## P618-081 (DSP topology route closed: no low ADSP address available)

- Tried to move the ADM topology payload below 4G, since every working
  ADSP buffer is low DDR and the HAL cal buffer sits at ~6G:
  kmalloc(GFP_DMA32) gave 0x1d36aa000 (7.3G) and kmalloc(GFP_DMA) gave
  0x121674000 (4.85G) - this arm64 kernel has no usable low zone, so the
  sub-4G test cannot be forced that way.
- The GFP_DMA build skips the DSP command when the address is still above
  4G, so the ADSP was not touched on 21ef6c97a: no DSP errors this boot and
  speaker sound is fine (user confirmed).  The Dolby settings crash on
  this boot was again the DMS HAL not running; restarting it fixes the app.
- Conclusion: with a physical address the ADSP ignores
  ADM_CMD_ADD_TOPOLOGIES (no response, ADM wedges; reproduced at 5.8G and
  7.8G), and we cannot produce a lower address or an ADSP IOVA for the HAL
  cal buffer in mainline.  The 4.19 HW DAP route is therefore closed; the
  remaining Dolby option is the userspace SW DAP path (libswdap), which
  processes audio on the AP but is bypassed by the HyperOS stack's pregain.

## P618-082 (PATH 1 build 1: ADM cal buffer on the audio SMMU IOVA)

- Hypothesis: ADM_CMD_ADD_TOPOLOGIES was ignored/wedged because the payload
  address was a high DDR physical address. On 4.19 the cal buffer comes from
  msm_audio_ion, an SMMU client: the stock DT (official vendor_boot DTB,
  qcom,msm-audio-ion) has iommus = <&apps_smmu 0x1801 0x0>,
  qcom,iommu-dma-addr-pool = <0x10000000 0x10000000>,
  qcom,smmu-sid-mask = <0x0 0xf>. So the address 4.19 handed to ADM was an
  APPS-SMMU IOVA, not a physical address.
- 6.18 equivalent device (VERIFIED live): q6asm-dais
  (17300000.remoteproc:glink-edge:apr:service@7:dais) is attached to
  apps_smmu with SID 0x1801 (live DT iommus = <0x31 0x1801 0x0>; dmesg
  "Adding to iommu group 28"); its PCM buffers are DMA-mapped through that
  context bank and the ADSP consumes them.
- 4.19 packet reference (techpack source; no runtime ADM packet capture exists
  in the workspace): map opcode 0x10322, pool 3 (SHMEM8_4K), property_flag 0,
  one region; ADM_CMD_ADD_TOPOLOGIES 0x10335 with {payload_addr_lsw/msw,
  mem_map_handle, payload_size}. Byte comparison of the packets built from
  both trees: MAP identical; ADD identical on the wire (the only build-level
  difference is the src/dest svc/domain header fields, which apr_send_pkt
  overwrites from the apr_device in both kernels).
- Change (single): adm_add_custom_topologies() allocates the topology copy
  with dma_alloc_coherent() on the q6asm-dais device after
  dma_set_mask_and_coherent(DMA_BIT_MASK(32)), and uses the returned IOVA as
  payload_addr for both ADM_CMD_SHARED_MEM_MAP_REGIONS and
  ADM_CMD_ADD_TOPOLOGIES. The GFP_DMA kmalloc and the above-4G skip are
  removed; the buffer stays mapped for the driver lifetime.
- Prediction: the map returns a handle; ADD_TOPOLOGIES gets an ADM basic
  response (topo_stat=0, no timeout); the ADM stays responsive (speaker keeps
  working); Dolby/MiSound toggles change the output.
- Falsification: map error, ADD timeout/DSP error again, or ADM wedge/silence
  despite a 32-bit SMMU IOVA.
- Build attempt 1 (run 50496587809) FAILED to compile: q6adm.c:650 still
  referenced the removed topo_size field. Fixed (no behavior change) and
  rebuilt; no device action.
- Build 1 image: run 50497133096 SUCCESS, ci-output Image SHA-256
  F6E62B456331BF0B10FE9DA214550BA01C51E3F7E5F92372BDDD7B503F2F77E0 (matches
  SHA256SUMS). Repacked (gzip kernel, same ramdisk and cmdline) into
  boot_b_p618-082.img SHA-256
  3F933AA90BE47D75B087607B39112DB88B958B26D95B916315DDFEC0C4C88B1F.
  Pre-write boot_b backup: boot_b_backup.img (201326592 B, device+host
  SHA-256 8CE21A48418154B0F06BFD0936636950FFEE473C4C2DD4E01CF6ABD154347634).
  Write via dd, readback VERIFIED 3f933aa9...
- RESULT: FAIL. On the new kernel the map was accepted with a real
  32-bit SMMU IOVA: `custom topology iova 0x00000000ff5fe000 size 5556`,
  `map rsp payload[0]=0xb10083e8`. No ADD response followed; the ADM
  wedged and the device rebooted (adb lost at ~40 s, uptime reset; the
  owner reported lock-screen hangs and restarts). No pstore record of that
  boot survived (the pulled ramoops records predate it). boot_b restored
  from the verified backup via fastboot; the tablet boots normally again
  (build 2026-12-19 13:41:12 UTC, boot_completed=1).
- Why this closes the address theory: the payload already sat at a valid
  apps_smmu IOVA for the audio SID (the same context q6asm-dais uses for
  its PCM buffers), not a high DDR physical address, and the ADSP still
  ignored the ADD and wedged. The remaining 4.19 difference would only be
  the exact IOVA range (4.19 audio-ion pool 0x10000000-0x20000000 vs our
  allocator's 0xff5fe000).


## P618-083 (PATH 1 build 2: send the ADM-specific type-10 topology, not the common type-39 container)

- Deep research (three parallel agents over the 4.19 techpack sources, the
  ADSP firmware and the vendor ACDB) found one substantive difference the
  IOVA change did not touch:
  - 4.19 q6adm consumes ADM_CUST_TOPOLOGY_CAL_TYPE (10) for the custom
    topology ADD (dsp_q6adm.c:4281-4283 get_cal_type_index, :4479-4483
    registration, :3258-3260 send call). CORE_CUSTOM_TOPOLOGIES_CAL_TYPE (39)
    has NO consumer in the 4.19 ADM (only size-table entries in
    dsp_audio_cal_utils.c). The 6.18 port registered and sent type 39.
  - The type-39 block is a 102-record common container (from ACDB tag
    0x1000FF51, 5556 B, the only 0x15B4 TLV in the ACDB) mapping dozens of
    topology ids (ADM/AFE/ASM/LSM/Dolby) to module lists. Parsed as a
    single-topology list by the ADM it can walk far past the 8 KB mapped
    region - consistent with no response at all (INFERRED).
  - The ADSP firmware knows 0x1000a100 (module registry in adsp.b11) but not
    0x10010315; no evidence of a signed/range check on the payload address
    was found (the ADM opcode handler could not be pinned without a Hexagon
    disassembler with symbols).
  - Timing difference (minor): 4.19 sends the ADD at COPP allocation with
    the real topology already stored; 6.18 sends it at the top of
    q6adm_open with NULL_COPP_TOPOLOGY.
- Hypothesis: the ADM wedges because it is fed the common type-39 container
  instead of the ADM-specific type-10 custom topology block that 4.19 sends.
- Change (single): q6adm registers ADM_CUST_TOPOLOGY_CAL_TYPE (10) (instead
  of 39) and adm_add_custom_topologies() consumes type 10. It logs the block
  size, map size, source paddr and first 32 bytes. The SMMU IOVA allocation
  from P618-082 is unchanged.
- Prediction: the log shows the type-10 block; ADD gets an ADM response
  (accepted, or an explicit DSP error) and does not wedge; if accepted the
  COPP opens with the MiSound topology and Dolby/MiSound toggles change the
  output.
- Falsification: no type-10 block arrives, or the ADM wedges again -> the
  payload content is not the discriminator and the address/ADM state theory
  must be revisited.
- RESULT: INCONCLUSIVE / no ADD. On the flashed kernel (build 2026-12-19
  15:12:28 UTC) the HAL never SETs type 10: the q6cal log shows only
  cmd=200 cal_type=10 ... mem=17 (allocate), no cmd=203 set, while type 39
  is set with 5556 B. So topo_pending never armed and no map/ADD was sent; the
  ADM stayed healthy. The COPP opened with the default 0x10312. The same boot
  also exposed a second failure: Failed to send APR packet /
  cal type 11 send: -22 for the 4624-byte ADM audproc block - the in-band
  SET_PP_PARAMS_V5 exceeds the APR/glink message size (4.19 sends it
  out-of-band through the mapped cal buffer).

## P618-084 (PATH 1: open the COPP with the ACDB topology directly, no ADD)

- Hypothesis: the MiSound COPP open with 0x1000a100 was rejected in P618-079
  only because the ADM had already been wedged by the preceding failed
  ADD_TOPOLOGIES. The ADSP firmware already contains topology 0x1000a100
  (adsp.b11 module registry), and the P618-083 boot shows the COPP opens
  cleanly when not preceded by an ADD. So the ADD may not be needed at all.
- Change (single): q6adm_open() now uses the topology id from the ACDB
  type-9 cal (0x1000a100) for ADM_CMD_DEVICE_OPEN_V5 unconditionally instead
  of only after a successful ADD; if the DSP rejects it, the existing retry
  opens the requested default topology so sound cannot be lost.
- Prediction: the open of 0x1000a100 succeeds (ADM_CMDRSP_DEVICE_OPEN_V5
  with a valid copp_id) and the DAP_offload effect can be enabled; if it is
  rejected, the default-topology retry keeps the speaker working and the log
  shows the explicit DSP error.
- Falsification: open rejected and/or DAP still cannot be enabled or does
  not change the output.
- RESULT: FAIL (topology rejected). pstore from the flashed boot:
  	opology cal: ret=0 topology=0x1000a100 arg=0x10312,
  
sp opcode 0x110e8 token 0x380000, cmd = 0x10326 return error = 0x3,
  DSP returned error[3],
  open with topology 0x1000a100 failed -22, retry 0x10312, then
  
sp opcode 0x10329 (default topology opens fine). So the DSP rejects
  0x1000a100 until the topology modules are loaded, and the ADD is required
  after all. The same boot then hit a vendor audio service crash loop
  (... is crashing, attempting a vendor restart) and init rebooted the
  device repeatedly. boot_b restored from the verified backup via fastboot;
  the tablet is stable again on the 13:41:12 UTC build.


## P618-085 (PATH 1: send the ADM PP calibration out-of-band with the 4.19 ABI)

- Deep research result: 4.19 sends the ADM_AUDPROC/AUDVOL cal blocks OUT OF
  BAND: send_adm_cal_block() fills mem_hdr {data_payload_addr_lsw/msw,
  mem_map_handle} and calls adm_set_pp_params(..., &mem_hdr, NULL,
  payload_size) (dsp_q6adm.c:2199-2249, :1028-1098). Each cal block was
  mapped at SET time and cal_block->map_data.q6map_handle was cached.
- The 4.19 SET_PP_PARAMS_V5 wire layout is: apr_hdr, mem_hdr{addr_lsw,
  addr_msw, mem_map_handle}, payload_size, param_data
  (include_dsp_apr_audio-v2.h:623-647). Our port had {hdr, payload_size,
  mem_hdr{handle, lsw, msw, size}, param_data}: wrong order plus an extra
  field, so even in-band params were malformed, and the observed 4624-byte
  audproc block also exceeds the APR/rpmsg message size (send failed -22).
- Also parked: the type-10 custom topology route. This HAL never SETs cal
  type 10 (only ALLOCATE), so ADM_CMD_ADD_TOPOLOGIES cannot be tested with
  the block 4.19 actually consumes; type 39 wedges the ADM.
- Hypothesis: the ADM/DAP calibration never reaches the DSP because the
  audproc cal is sent in-band with the wrong ABI. With the 4.19 ABI and an
  SMMU-IOVA out-of-band payload the ADM will accept it, and the Dolby
  sound-effects page (which crashes on AudioEffect getParameter) will work.
- Change (single): fix the ADM_CMD_SET_PP_PARAMS_V5 layout; send the ADM
  audproc/audvol cal blocks out-of-band from a 16 KB dma_alloc_coherent()
  buffer on the q6asm-dais apps_smmu device (SID 0x1801), mapped once with
  ADM_CMD_SHARED_MEM_MAP_REGIONS (pool 3, property 0) and reused. Also
  reverts P618-084's forced 0x1000a100 open back to the baseline guard
  (the DAP is a module of the default COPP topology, not 0x1000a100).
- Prediction: cal type 11 send: 0 (ADM acks SET_PP_PARAMS_V5), no wedge,
  speaker keeps working; the Dolby EQ page stops crashing and Dolby/MiSound
  toggles change the output.
- Falsification: send still fails, the ADM wedges, or the crash persists.
- Result: PENDING.


## P618-086 (PATH 1: correct ADM_CMD_SET_PP_PARAMS_V5 opcode)

- P618-085 result: the SMMU-mapped PP payload now reaches the ADM
  (map rsp payload[0]=0xb0f6c4f8), but the DSP answered error[3]
  (EBADPARAM) to the SET_PP_PARAMS packet.
- Finding: cross-checking every ADM opcode against the 4.19 header showed
  ADM_CMD_SET_PP_PARAMS_V5 was defined as 0x00010316 in the port. 0x10316 is
  ADM_CMD_COPP_OPENOPOLOGY_ID_MIC_STEREO_AUDIO_COPP, a topology ID constant,
  not a command. The real opcode is 0x00010328
  (include_dsp_apr_audio-v2.h:614). All other ADM opcodes match 4.19.
- Hypothesis: the ADM rejected the params because 0x10316 is not a valid
  SET_PP_PARAMS command; with 0x10328 the out-of-band calibration will be
  accepted.
- Change (single): ADM_CMD_SET_PP_PARAMS_V5 = 0x00010328.
- Prediction: cal type 11 send: 0 (ADM acks the SET_PP_PARAMS basic
  response), no wedge, speaker keeps working; the Dolby sound-effects page
  stops crashing and Dolby/MiSound toggles change the output.
- Falsification: DSP error again, a wedge, or the crash persists.
- Result: PENDING.


## P618-087 (PATH 1: ADM_CMD_DEVICE_OPEN_V8 for the ACDB COPP topology)

- P618-086 result: FAIL. With opcode 0x10328 and the out-of-band payload the
  device froze at the lock screen after unlock, twice (boot_b restored from
  the verified backup both times). A persistent kernel-log capture was not
  running inside that boot, so the ADM response is unknown; the freeze is a
  reliable consequence of the change.
- Research: the 4.19 ADM driver does not use ADM_CMD_DEVICE_OPEN_V5 on this
  firmware. It sends ADM_CMD_DEVICE_OPEN_V8 (0x1036A) when the ADM API
  version is >= 3 (dsp_q6adm.c open_v8 path, topology_id at the start of the
  payload, followed by a variable endpoint payload). Our port only had V5.
  V5 opens work for the default topology but V5 with topology 0x1000a100 is
  rejected with EBADPARAM (P618-084 pstore).
- Hypothesis: the legacy V5 open cannot create a COPP with an ACDB topology;
  V8 is the interface the DSP expects for it, and with V8 the MiSound
  topology opens and the DAP effect can initialise.
- Change (single): port ADM_CMD_DEVICE_OPEN_V8 (struct, endpoint payload,
  command/response handling, basic-response routing), select it when
  adm->ainfo.api_version >= 3 and log the API version; use the ACDB cal
  topology for the open. Safety interlocks: the existing default-topology
  retry stays, and the ADM calibration send is skipped until a topology has
  been accepted (topo_ready) and the COPP is off the default topology, so a
  mismatched calibration can no longer hang the ADM.
- Prediction: ADM api version N (N >= 3); the 0x1000a100 open returns a
  copp id (or an explicit DSP error, then the 0x10312 retry keeps sound);
  the tablet does not freeze; if the open succeeds the Dolby sound-effects
  page stops crashing.
- Falsification: V8 open rejected with the same error, or another freeze.
- RESULT: FAIL (topology still rejected, no freeze). V8 was used
  (cmd = 0x1036a return error = 0x3, DSP returned error[3],
  open with topology 0x1000a100 failed -22, retry 0x10312, then
  
sp opcode 0x1036b for the default topology). So the ADM API is >= 3 but
  the DSP rejects 0x1000a100 with V8 as well: the topology must be loaded
  first. The calibration interlock worked: cal type 11 send: -95, nothing
  was sent to the ADM and the tablet stayed up. Conclusion: the open cannot
  succeed until the ADM has the topology, and the only source 4.19 used
  (cal type 10) is never delivered by this HAL.


## P618-088 (video: real 4K hardware-decode research, no boot change)

- No kernel or boot change. Three parallel research agents assessed the real
  4K fix for NewPipe: (a) port 4.19 msm_vidc, (b) a Venus-backed V4L2 proxy
  for the vendor codec2 HAL, (c) the Venus baseline.
- Summary: 4K currently runs on c2.android.vp9.decoder (software, ~170 frames
  dropped per 5 s, render ~116 ms/frame). Venus is operational and supports
  VP9 4K; the vendor codec2 HAL only speaks the msm_vidc ABI (/dev/video32,
  USERPTR + fd in reserved[], 26 private controls, 8 private events). The
  4.19 msm_vidc drop is 35.7k lines with several downstream-only dependencies;
  a Venus proxy shim is estimated at 2.5-5k lines and can cover non-secure
  playback, while secure/DRM needs the msm_vidc port or a rewritten C2
  component.
- Full findings, dependency tables, HAL ABI surface, Venus caps, staged plans
  and risks: docs/VIDEO_HW_DECODE_RESEARCH.md.


## P618-089 (PATH 1 build 3: filtered MiSound-only topology map)

- Firmware research (background agent, all six executable ADSP segments):
  the loader record is {type, topology_id, version, n_modules,
  {module_id, u16 field, u16 flag} * n} - the SAME layout as the ACDB common
  records at word granularity. The AMDB registry insert b023fa00 keys on
  record[1] (topology id) and stores the module array; the count-prefixed
  walker b07ad150 accepts count 1..0x1000 and registers each record. So the
  5556-byte container is format-compatible, but with count=102 it registers
  topologies for AFE/ASM/LSM as well, and the ADM then tries to load modules
  it does not own -> wedge (INFERRED).
- Hypothesis: the ADM only wedges on records it cannot own; a container with
  just the MiSound record (0x1000a100, modules 0x1000a106/0x1000a100/
  0x100108db, all present in the ADSP registry) is accepted and enables the
  topology open.
- Change (single): adm_add_custom_topologies() filters the type-39 container
  to records with topology id 0x1000a100 (count-prefixed, bounds checked)
  and maps/sends only that 44-byte payload; type 39 is registered again
  (type 10 is never SET by this HAL).
- Prediction: map succeeds, ADD gets an ADM response with status 0 (no
  wedge), topo_ready becomes true, the next COPP open with 0x1000a100
  succeeds, and Dolby/MiSound toggles change the output.
- Falsification: another wedge/reboot, or the open is still rejected.
- RESULT: FAIL. The filtered 44-byte MiSound map also wedges the ADM. The
  device dropped at ~37 s during the first audio open; the persistent kernel
  log capture (started at 16.6 s) ends at 00:44:49 without flushing the ADD
  lines, but confirms ADM api version 4 (V8 path). boot_b restored from the
  verified backup; the tablet boots normally.
- Conclusion after three wedges (high DDR physical, SMMU IOVA full container,
  SMMU IOVA MiSound-only): the ADM ADD path is not usable with any payload
  source available on this ROM. It is parked until the actual 4.19 type-10
  payload or a 4.19 runtime ADM capture can be obtained.


## P618-090 (ground truth: stock ADM never sends ADD_TOPOLOGIES)

- No boot change. Offline analysis of the stock 4.19 stack (details and
  reproduction in docs/ADM_TOPOLOGY_GROUND_TRUTH.md).
- Stock q6adm is closed-source vendor code in audio_q6.ko (not stripped).
  Decoding its get_cal_type_index jump table shows cal type 10 maps to
  ADM_CUSTOM_TOP_CAL but cal type 39 (CORE_CUSTOM_TOPOLOGIES) maps to
  ADM_AUDPROC_CAL - so the 5556-byte container the HAL sends is audproc
  calibration, never a topology.
- Scanning every stock audio module for the movz/movk immediate pair of the
  topology opcodes: ADM_CMD_ADD_TOPOLOGIES (0x10335) is constructed nowhere.
  ASM (0x10dbe) and AFE (0x100f8) custom topology sends do exist. The 4.19
  source path (send_adm_custom_topology, raw ADM_CUSTOM_TOP_CAL block, no
  filtering or count prefix) is simply never fed on this device.
- The live HAL never SETs cal type 10 with data (q6cal log: only ALLOCATE);
  type 39 arrives with cal_size 5556.
- Independent ACDB parse: Forte_Global_cal.acdb is a QCMSNDDB container
  (16-byte header, GCDB section header, packed {tag,len,data} TLVs; DATAPOOL
  at 0x24a = 34 length-prefixed blobs). Blob 0x87ec (0x15b4 bytes) is
  byte-identical to the type-39 container the HAL sends
  (sha256 1763dd23...). Cross-check agrees with the HAL/stock picture.
- ADSP registry region in adsp.b11 already contains 0x1000a000, 0x1000a100,
  0x1000a101 and 0x1000a106 (not 0x100108db, 0x10010315, 0x1002a000).
- Conclusion: P618-089 is resolved - a type-10 payload cannot exist on this
  ROM and the ADM ADD path is not stock behavior. It is the direct cause of
  the three ADM wedges. Next: harden q6adm (dead latch on timeout, emergency
  state dump for pstore), then bring the cal routing back to stock (type 39
  as audproc, no cal-topology substitution) and test the PP-params send.


## P618-091 (hardening: ADM dead latch, SSR guard, emergency state dump)

- Motivation: P618-090 proved the ADD_TOPOLOGIES path is not stock behavior;
  the three ADM wedges (P618-082/084/089) each cost the log and reboot-looped
  the tablet. No DSP payload experiment runs again until a failure cannot
  loop or lose its evidence.
- Change (kernel only, q6adm):
  * a 32-entry in-memory event ring records opcode, token and status of every
    ADM command send/response;
  * a no-response timeout latches the ADM dead for the rest of the boot
    (adm_dead) and dumps the ring plus the failure reason with dev_emerg, so
    the console buffer - which pstore captures on the next boot - always has
    the last commands; a DSP that answers with an error does not latch;
  * once latched, q6adm_open returns -ENODEV, no ADM packet is sent, and the
    default-topology retry is skipped (no reboot loop from repeated pokes);
  * the cal/balloon entry points (add topologies, PP cal map, cal region
    map) refuse to run when the ADM is dead or q6core_is_adsp_ready() is
    false (ADSP SSR), instead of sending into a restarted/gone DSP.
- Hypothesis: the wedge is an ADM that accepts a packet and never responds;
  latching on the first timeout plus an immediate emergency dump preserves
  the evidence and stops the loop without changing healthy audio behavior.
- Prediction: normal boot/playback unchanged (no new errors, speaker works),
  and the next forced failure produces one "ADM latched dead" + event lines
  in pstore instead of a frozen tablet.
- Falsification: a wedge without the latch/dump firing, or any regression in
  normal playback.
- Result: PENDING (build via CI).


- RESULT: MIXED (evidence captured, tablet still rebooted). The build booted
  and pstore (console-ramoops) shows exactly the intended trail:
  	add topologies timed out
  	ADM latched dead after Add topologies (status -110), no further ADM commands this boot
  	Failed to close copp -19
  then "watchdog: Watchdog detected hard LOCKUP" ~10 s later and a reboot
  loop (uptime 0 min on reconnect). So the ADD path still fires on every
  boot (the HAL SETs cal type 39 at init), the latch prevents further pokes
  but cannot prevent the lockup that follows the wedged ADM, and the new
  DMS KSU module (started at 8 s) made the first COPP open happen at boot
  instead of at first playback. The DMS module was disabled again and the
  tablet is expected to idle-stable until the ADD path is removed.


## P618-092 (remove the non-stock ADM ADD_TOPOLOGIES and topology substitution)

- Finding (P618-090/091): the stock 4.19 stack never sends
  ADM_CMD_ADD_TOPOLOGIES (opcode absent from every stock audio module) and
  never substitutes the ACDB topology in adm_open (no such logic in the
  4.19 source). Cal type 39 maps to ADM_AUDPROC_CAL in the stock vendor
  kernel, not to the custom topology slot. Our port did both, and every
  attempt to send ADD wedged the ADM (P618-082/084/089/091).
- Change (single): remove adm_add_custom_topologies(), adm_filter_topology(),
  the cal-topology substitution (adm_get_cal_topology and its match/read
  helpers), the topo_pending/topo_ready state and buffers, and the
  ADM_CMD_ADD_TOPOLOGIES response case; register cal type 39 as a plain
  calibration block (adm_set_cal, like the other ADM cal types) and drop the
  topo_ready gate that suppressed ADM audproc/audvol sends. The P618-091
  dead latch and event dump stay.
- Hypothesis: the ADM wedge is caused only by the non-stock ADD packet (and
  the bogus 0x1000a100 open); without them the ADM behaves as stock and the
  audproc/audvol PP calibration can be delivered normally.
- Prediction: clean boot, no "ADM latched dead" and no watchdog; speaker
  playback works; MiSound sound-effects page opens without the Dolby crash
  (with the DMS userspace module), and cal type 11/39 sends report 0 or a
  plain DSP rejection instead of a wedge.
- Falsification: another wedge/reboot, or loss of normal playback.
- Result: PENDING (build via CI).


## P618-093 (send the ADM audproc/audvol PP calibration for null-topology COPPs)

- Finding: P618-092 is a PASS for stability: clean boot, no ADM ADD and no
  "ADM latched dead", ADM answers the V8 open (0x1036b) and the shared-mem
  map (0x10323); the MiSound sound-effects activity opens with DMS running
  and DlbDapEffectContext now receives EFFECT_PARAM_CPDP_VALUES updates (the
  old getDapParameter crash is gone). Remaining gap: "cal type 11 send: -95".
- Cause of -95: q6adm_send_pp_params_mem() refuses to send when the COPP was
  opened with ADM_NULL_COPP_TOPOLOGY (0x10312), which is exactly the topology
  this HAL requests. The 4.19 source has no such guard: send_adm_cal() sends
  ADM_AUDPROC/PERSISTENT/AUDVOL for every copp (dsp_q6adm.c:2400-2460), and
  the stock vendor module does the same.
- Change (single): drop the null-topology guard in q6adm_send_pp_params_mem.
- Hypothesis: the guard is a port artifact; with it gone the audproc block
  (4624 B, ACDB-backed, mapped through SMMU IOVA and sent with the 4.19
  SET_PP_PARAMS_V5 ABI) reaches the ADM and configures the DAP module of the
  default COPP.
- Prediction: "cal type 11 send: 0" (or a plain DSP error, no wedge), the
  tablet stays up, and Dolby/MiSound toggles change the speaker output.
- Falsification: a timeout/wedge, a reboot, or the toggles still do nothing.
- Result: PENDING (build via CI).


- RESULT: FAIL (ADM hangs on the PP send to a null-topology COPP). The boot
  succeeded and the MiSound activity ran, but the first SET_PP_PARAMS to the
  0x10312 COPP never got a response. Pstore (console-ramoops, pulled before
  the next reboot) shows, with the P618-091 safety net working as intended:
  	qcom-q6adm: ADM copp cmd timedout
  	qcom-q6adm: ADM latched dead after copp cmd (status -110), no further ADM commands this boot
  	qcom-q6adm: ADM ev 1 op 0x1036a tok 0x380000 st 0
  	watchdog: CPU7: Watchdog detected hard LOCKUP on cpu 0
  So the V8 open succeeded (status 0), the map succeeded, and the ADM then
  hung on SET_PP_PARAMS - the same failure as P618-086, now with clean
  evidence. The null-topology guard was correct; it was restored with a
  comment and boot_b was reflashed with the P618-092 image.
- Open question for the next offline step: the 4.19 header says the ADM
  uses ADM_CMD_SET_PP_PARAMS_V6 when q6common_is_instance_id_supported(),
  and the param header format differs (instance id). Our port always sends
  V5. Compare the 4624-byte ACDB audproc blob's record/header layout with
  the V5 vs V6 param_hdr definitions before the next DSP attempt.


## P618-094 (offline: V5/V6 lead closed, P618-093 timeout corrected)

- No boot change. Follow-up on the open question from P618-093.
- Stock q6adm opcode scan (audio_q6.ko, movz/movk immediate pairs):
  ADM_CMD_SET_PP_PARAMS_V5 (0x10328) is built in send_adm_apr, while
  ADM_CMD_SET_PP_PARAMS_V6 (0x10329), GET_PP_PARAMS_V6 (0x10331) appear
  nowhere. The stock kernel on this firmware always uses V5, so our V5 is
  correct and the V5/V6/instance-id lead is closed.
- adm_remap_and_send_cal_block (stock, .text+0x93f0) builds
  mem_mapping_hdr{data_payload_addr_lsw = cal_block->cal_data.paddr,
  msw = upper bits, mem_map_handle = cal_block->map_data.map_handle} and
  calls adm_set_pp_params(port, copp, &mem_hdr, NULL, cal_block->cal_data.size)
  - the raw cal block out of band, exactly like the port. adm_send_calibration
  (.text+0xa200) is a separate in-band API and not the cal path.
- Correction to P618-093: the pstore event ring contained only
  "ADM ev 1 op 0x1036a st 0" (the V8 open), so the timed-out command was the
  shared-mem map (adm_wait_for_topo), not the SET_PP_PARAMS. The boot log then
  shows "routing for stream 5 failed" and a q6asm-dai ASoc timeout at 43 s,
  i.e. the ADSP stopped responding after the open, before any PP payload was
  sent. The "map succeeded, then PP hung" reading in P618-093 was wrong.
- Implication: the next DSP step is not another send. Either the ADM
  firmware's PP/map handling needs to be understood offline, or the cal
  block selection must be proven identical to stock (adm_find_cal matches
  path+app+acdb+rate exactly and falls back to app type; the port's match is
  lenient). A read-only q6cal debugfs dump of stored blocks would give the
  exact payloads without touching the DSP.


## P618-095 (why toggling Xiaomi Sound / Dolby is not audible)

- No boot change. Device runs P618-092 with DMS up and the MiSound
  sound-effects UI working, but toggling Xiaomi Sound / Dolby changes
  nothing audible.
- Audio policy shows the output mix (I/O handle 13) carrying two effects:
  "MiSound" (libmisoundfx.so, Disabled) and "DAP_offload" (libhwdap.so,
  Enabled, Active). audio_effects.xml maps the dap effect UUID
  9d4921da-8225-4f29-aefa-39537a04bcaa to libhwdap.so.
- libhwdap.so is only 103 KB and its symbols are DlbEffectQdspDap /
  EffectQdspDap / DapEffectContext / connectDolbyService - it is a proxy
  that ships DAP parameters to the QDSP DAP module through DMS. The actual
  processing library, libswdap.so (2 MB, full CPDP chain), exists in
  /vendor/lib64/soundfx but is not referenced by audio_effects.xml.
- The parameter sink is missing in our kernel: `tinymix` lists 1205
  controls and none match dap/dolby/ds2. The stock 4.19 kernel had the
  msm-ds2-dap-config mixer controls (asoc_msm-ds2-dap-config.c) that the
  HAL writes and that end in adm_set_pp_params -> SET_PP_PARAMS.
- Conclusion: the toggles are silent because (1) the DAP parameter
  control surface is not ported into the 6.18 kernel and (2) even with it,
  SET_PP_PARAMS to the null-topology COPP hangs the ADM (P618-093). Both
  must be solved for audible Dolby. A possible shorter path is making the
  dap effect use the software DAP (libswdap.so) instead of the DSP proxy,
  but DMS drives the hwdap interface, so that needs verification in the
  Dolby HAL, not in the kernel.


## P618-096 (no DAP control surface to port - the PP path is the only one)

- No boot change. Research toward the requested DAP control surface port.
- Stock audio_platform.ko registers the Dolby DAP controls through
  msm_dolby_dap_add_controls, but in this vendor build that function (and
  msm_dolby_dap_init/deinit) are 4-8 byte no-op stubs: CONFIG_DOLBY_DAP is
  not enabled in the stock kernel either. tinymix on our kernel (1205
  controls, none dap/dolby/ds2) therefore matches stock, not a port gap.
- The real DAP parameter path (from the vendor libraries):
  libhwdap.so (dap effect) dlopens libqtigef.so and links
  libdapparamstorage.so + vendor.dolby.hardware.dms@2.0. libqtigef exports
  audio_extn_gef_{get,store,retrieve,send}_audio_cal - the HAL callback
  bridge - so the parameters end in /dev/msm_audio_cal (q6cal) and are
  delivered by q6adm with SET_PP_PARAMS, exactly the path P618-093 tested.
- Conclusion: there is no separate control surface to port. The only
  remaining kernel work is making the PP send safe and correct. Before
  another DSP attempt we need the exact cal block bytes the HAL stores
  (they are assembled by libacdbloader and are not a single DATAPOOL blob),
  so a read-only q6cal debugfs dump is the next step.


## P618-097 (read-only q6cal debugfs dump of stored calibration blocks)

- Motivation: P618-096 showed the only remaining path is q6cal ->
  q6adm SET_PP_PARAMS, and P618-093 proved a send can wedge the ADSP. To
  compare what we send with what the DSP expects we need the exact bytes
  the HAL stores: libacdbloader assembles them, so they are not a single
  DATAPOOL blob.
- Change (single): q6cal registers /sys/kernel/debug/q6cal_blocks (0400).
  For every stored block it prints cal type, buffer number, size, map size,
  paddr, stale flag, the cal_info bytes and a hex dump of up to 32 KiB of
  the mapped payload. Read-only; no DSP interaction.
- Hypothesis: the stored blocks are complete enough to identify the module
  and parameter headers the ADM will parse, so the next SET_PP_PARAMS can be
  validated offline instead of guessed.
- Prediction: the dump shows type 11 blocks of 4624 and 1132 bytes, type 39
  of 5556 bytes, and type 16 (19508) - the sizes q6cal logged - and the
  payload of the ADM blocks parses as a sequence of {module_id, param_id,
  param_size, data} records.
- Falsification: file missing, or blocks with size 0.
- Result: PENDING (build via CI).


- RESULT: PASS (dump works, evidence recovered). After flashing 54f46190e and
  mounting debugfs at /sys/kernel/debug, /sys/kernel/debug/q6cal_blocks
  reads as root (39863 bytes, saved at out/p618-082/q6cal_dump.txt). Stored
  blocks after a boot: type 9 size 0 x2, type 11 buf0 4632 B, type 11 buf1
  1132 B, type 12 size 0 x2, type 39 5556 B, type 50 size 0.
- Payload analysis (V3 param headers, 16-byte {module_id, instance_id,
  reserved, param_id, param_size}):
  * type 11 buf0 (4632 B) = 97 records, modules 0x1000a100, 0x1000a106,
    0x100108db, 0x10027053 - i.e. the MiSound/DAP parameter set.
  * type 11 buf1 (1132 B) = 10 records, modules 0x1031f, 0x10719, 0x1091f,
    0x10943, 0x10c35.
  * type 39 (5556 B) = the topology container (count 0x66 + records), not a
    param header stream.
- Note: the 4.19 stock kernel always uses SET_PP_PARAMS_V5 (P618-094) while
  the payload carries V3 instance-id headers, so header format is not the
  wedge cause by itself; the ADM hang at the shared-mem map step (P618-094)
  remains nondeterministic and unexplained.
- Debugfs is not mounted by default on this ROM; mount -t debugfs none
  /sys/kernel/debug is needed after each boot to read the dump.


## P618-098 (where the Xiaomi Sound / Dolby toggle actually goes - uprobe evidence)

- No boot change. Ran the toggle myself on Settings > Sound > Sound
  effects (com.miui.misound page: "Dolby Atmos" / "Xiaomi Sound" spinner,
  "Dolby effects", "Equalizer") and on the EQ presets, with music playing.
- Method: ftrace uprobes (tracefs) on every exported function of
  /vendor/lib/soundfx/libhwdap.so and libmisoundfx.so. Note audioserver is
  32-bit and maps the 32-bit libs, so probing /vendor/lib64 first gave no
  hits for the wrong reason; the 32-bit probes were registered (184 events)
  and verified before the final run.
- Result: zero hits in all functions, including EffectQdspDap::setParam,
  commitChangedParams and QdspDriver::setParam, for both the Dolby/Xiaomi
  Sound switch and EQ preset changes, with an active music track.
- The toggle does write /data/vendor/dolby/dax_sqlite3.db (mtime changes
  around the tap), i.e. it is stored in the Dolby parameter database and
  applied later through the HAL calibration path (P618-096: libqtigef ->
  /dev/msm_audio_cal -> q6cal type 11 -> q6adm SET_PP_PARAMS), not by
  calling the effect library directly.
- Conclusion: the UI/DB/DMS half works. Audibility depends entirely on the
  ADM SET_PP_PARAMS delivery, which wedges the ADSP today (P618-093). The
  remaining Dolby work is the PP send, not the toggle plumbing.


## P618-099 (PATH 1: correlate ADM responses by token, then resend the PP cal)

- Finding: q6adm_callback only woke a waiting copp for a whitelist of
  echoed opcodes, and the waiter compared copp->result.opcode with the
  command opcode. Any other echoed opcode or a CMDRSP opcode was dropped,
  turning a delivered response into a 1 s timeout - and since P618-091 into
  a false "ADM latched dead". P618-087's log shows unmatched responses
  (rsp 0x10329 = ADM_CMDRSP_DEVICE_OPEN_V5, rsp 0x110e8) that never woke a
  waiter.
- Change: for basic responses wake the copp selected by the response
  token (the token already identifies port/copp) and track completion with
  a result_ready flag instead of opcode equality; log the response opcode
  on errors. Re-enable the PP send to the null-topology COPP (guard
  removed) because stock sends to the same COPP (P618-090/094/098).
- Hypothesis: the ADM does answer SET_PP_PARAMS; the earlier "wedge" was a
  missed response, not a DSP hang.
- Prediction: "cal type 11 send: 0" or a plain DSP error, no latch, the
  tablet stays up and Dolby toggles become audible.
- Falsification: "ADM copp cmd timedout" + latch again.
- Risk note: if the ADM really hangs, it boot-loops the tablet. Per the
  owner directive there is no rollback: read pstore through adb, fix
  forward in the next build.
- Result: PENDING (build via CI).


## P618-100 (gate the PP cal send behind a module parameter)

- P618-099 result: FAIL, and it boot-looped the tablet. The send ran at boot,
  the ADM did not answer, the latch fired, and the device rebooted
  repeatedly (pstore tail was flooded by SELinux audit spam, so no clean
  evidence was recovered; the tablet ended up in fastboot).
- Change (single): adm_send_cal_to_dsp() returns -EOPNOTSUPP unless the new
  q6adm module parameter send_pp_cal is 1
  (/sys/module/q6adm/parameters/send_pp_cal, default 0). A wedged ADM can no
  longer boot-loop the tablet, and the experiment is reproducible on demand.
  The P618-099 token-correlation fix stays.
- Hypothesis: the ADM hang is triggered by the PP cal send; gating it makes
  boot deterministic and lets us trigger the send deliberately.
- Prediction: boot is stable with the guard off, no ADM timeout; after
  enabling the parameter and playing audio, the ADM either acks, returns a
  DSP error, or latches - each readable because the next boot is stable.
- Falsification: a boot without any send still wedges, or the parameter is
  not writable.
- Result: PENDING (build via CI).


## P618-100 (gated PP cal send - result)

- Boot on the gated kernel is stable (send_pp_cal defaults to 0, so no send).
- With `echo 1 > /sys/module/q6adm/parameters/send_pp_cal` and music plus
  MiSound toggles, the tablet hung ("beep frozen") and rebooted once; the
  next boot is clean because the parameter resets to 0.
- Pstore (console-ramoops, clean because printk was set to 1 before the
  trigger) shows the ADM event ring:
    0x1036a open st 0, 0x10327 close st 0 (x3 more pairs),
    0x10328 SET_PP_PARAMS_V5 token 0x380000 st -110 (timeout)
  then "watchdog: Watchdog detected hard LOCKUP on cpu 0" 11 s later.
  The ADM firmware accepts the opens and then never answers SET_PP_PARAMS.
- CORRECTION to P618-094: its claim that P618-093 timed out at the shared
  memory map was wrong. The console text was "ADM copp cmd timedout" and
  the ring now confirms 0x10328. P618-093 hung on the PP send.
- Payload breakdown of the stored blocks (V3 16-byte headers):
  * type 11 buffer 0 (4632 B, 97 records, all instance 0):
    module 0x1000a100 x13, 0x1000a106 x4, 0x100108db x78, 0x10027053 x2
    (the DAP/MiSound parameter set).
  * type 11 buffer 1 (1132 B, 10 records): modules 0x1031f x3 (inst 0x8000),
    0x10719 (inst 0x8000), 0x1091f x2, 0x10943 x3 (one 580 B), 0x10c35.
    This block fits in-band (1132 + header < the ~4096 B rpmsg limit that
    rejected the 4632 B send with -22).
- Next experiment (needs a small build): a debugfs trigger that sends the
  buffer 1 block in-band first and then the buffer 0 records one at a time,
  to isolate which module/param makes the ADM firmware stop responding,
  without the shared-memory path.


## P618-101 (debugfs in-band bisection trigger for the ADM PP cal)

- Motivation: P618-100 proved the ADM firmware never answers the 4632-byte
  DAP block, and each attempt costs a reboot. The standard 10-record block
  (1132 B) fits the in-band rpmsg limit and is sent with the same V5 opcode
  by stock; the DAP block does not fit and must be split.
- Change (single): new write-only debugfs file
  /sys/kernel/debug/adm_pp_send. Input:
  "<port> <copp_idx> <block_size> <chunk_size> [start_rec] [max_recs]".
  It finds the stored ADM_AUDPROC cal block of that size and sends it in
  band in record-aligned chunks (default 3584 B) via SET_PP_PARAMS_V5,
  honouring start/max for bisection. The automatic send stays off
  (send_pp_cal=0), so boot is unchanged.
- Hypothesis: a specific DAP record (one module/param) makes the ADM
  firmware stop responding; the standard modules are fine.
- Prediction: sending block 1132 (buf 1) is accepted; bisecting block 4632
  (buf 0) finds a first record index after which the ADM goes silent.
- Falsification: no wedge at all, or the ADM wedges even on the first
  standard chunk.
- Result: PENDING (build via CI).


## P618-102 (q6adm: fix COPP kref use-after-free in find_copp)

- Motivation: the running build's dmesg shows `refcount_t: underflow;
  use-after-free` with `q6adm_find_copp+0xec/0xf4 <- q6adm_callback <-
  apr_rxwq` (twice, plus an "addition on 0" variant).
- Cause: q6adm_free_copp() sends ADM_CMD_DEVICE_CLOSE_V5 and only then
  removes the copp from copps_list. In that window the entry is still
  findable while its refcount is already 0, so the callback's kref_get()
  resurrects it and the following kref_put() underflows.
- Change (single): q6adm_find_copp() and q6adm_find_matching_copp() use
  kref_get_unless_zero() instead of kref_get().
- Hypothesis: the ADM callback must never revive a dying copp.
- Prediction: no refcount warning in dmesg after boot + playback; the
  open/close/PP paths behave as before.
- Falsification: the warning still appears.
- Result: PENDING (build via CI).


## P618-103 (in-band vs shared-memory ADM PP sends)

- Context: P618-101's debugfs trigger is live on the tablet. Correction:
  the stored DAP block is 4624 bytes (buf 0), not 4632 - the q6cal dump
  prints the payload size without the 8-byte cal_info; a trigger with
  4632 matched nothing ("packets 0 records 0").
- Experiment (no boot change, tinyplay COPP open port 56 copp 0):
  * full 1132-byte block in band (10 records): ADM answers 0x10328
    status 0x12 = ADSP_ENEEDMORE immediately; no wedge.
  * first 75 records of the 4624-byte block in band (3584 B): also 0x12,
    no wedge.
- Conclusion: the ADM firmware parses the DAP payload records in band and
  answers. The P618-100 wedge is specific to the shared-memory
  SET_PP_PARAMS (or its map/handle/address), not to the payload bytes.
- Change (single): adm_pp_send gains an optional `mem` argument; mem=1
  sends the selected records through adm_map_pp_cal +
  q6adm_send_pp_params_mem (the path the automatic cal send uses).
- Hypothesis: comparing the same block in band (answers) and via shared
  memory (wedges or answers) isolates the shared-memory path.
- Prediction if the shared-memory path is fine: mem=1 block 1132 -> 0x12
  response, no latch. If it wedges: the shared-memory path itself is broken.
- Falsification: no difference between the two modes.
- Result: PENDING (build via CI).


## P618-102 (q6adm kref fix) - result

- Built 613f65e74, flashed, booted. The refcount warning is gone (PASS on
  that), but the change broke COPP close: on the first playback the close
  command (0x10327) got no delivered response and the ADM latched dead
  ("ADM latched dead after copp cmd (status -110)", ~10 s after the COPP
  open; "Failed to close copp -110"). After that every ADM command in the
  boot returns -ENODEV, including the mem-mode PP trigger.
- Cause: q6adm_free_copp() sends the close while its own refcount is
  already 0. The callback's kref_get_unless_zero() refuses that copp, so
  its close response can never wake the waiter. The old kref_get()
  resurrected it (which delivered the response but caused the
  underflow/UAF warning).
- So the UAF and the close delivery need different mechanisms, see
  P618-104.

## P618-104 (deliver basic ADM responses under the list lock)

- Change (single): the APR_BASIC_RSP_RESULT path in q6adm_callback no
  longer looks the copp up with a reference. q6adm_signal_copp() walks
  copps_list under copps_list_lock, copies the result into the copp, sets
  result_ready and wakes its wait queue, then unlocks. The entry cannot be
  freed while it is touched because q6adm_free_copp() removes it from the
  list under the same lock only after its close has completed.
- The kref_get_unless_zero() in q6adm_find_copp()/find_matching_copp()
  stays for callers that really need to keep a copp.
- Hypothesis: close responses are delivered without reviving a dying
  copp, so no latch and no refcount warning.
- Prediction: playback open/close cycles no longer latch the ADM; dmesg
  has no refcount warning; the mem-mode PP trigger then runs on a live
  ADM.
- Falsification: a close still times out, or the warning returns.
- Result: PENDING (build via CI).


## P618-103 (in-band vs shared-memory) - result

- On b57bed712 (with the P618-104 close fix) and a live tinyplay COPP:
  `echo "56 0 1132 2048 0 0 1" > /sys/kernel/debug/adm_pp_send`
  -> map regions answered (0x10323, handle 0xb1057aa8), then
  `ADM copp cmd timedout (opcode 0x10328 rsp 0x0)` and the ADM latched.
  The DSP kept a loud beep playing and the tablet hung; owner moved it to
  fastboot and it was rebooted.
- Conclusion: the 1132-byte block that answers ENEEDMORE in band wedges the
  ADM when it goes through the shared-memory path. The payload is not the
  problem; the shared-memory path (handle/address/pool, or the ADM's read of
  that region) is. No further shared-memory sends until that is explained.
- Also from this boot: the close fix is in place and there was no refcount
  warning (only the PP timeout latch).

## P618-105 (keep sending in-band chunks after ENEEDMORE)

- Motivation: the ADM answers ENEEDMORE (0x12) for in-band PP packets and
  never wedges there. That status is literally "operation needs more data",
  so the ADM may accumulate a multi-packet parameter set.
- Change (single): q6adm_apr_send_copp_pkt reports copp status 0x12 as
  -EAGAIN (not -EINVAL), and the in-band chunk loop of adm_pp_send keeps
  sending the remaining chunks on -EAGAIN; any other error still stops it.
- Hypothesis: the DAP block is delivered as a sequence of in-band packets
  and the ADM returns 0 (or a non-ENEEDMORE error) when the set is complete.
- Prediction: `echo "56 0 4624 3584" > adm_pp_send` sends all records in two
  packets; the final response is not ENEEDMORE, no wedge, ADM stays alive.
- Falsification: every packet returns ENEEDMORE, or a wedge appears.
- Result: both packets sent (97 records), both answered 0x12 ENEEDMORE, no
  wedge, ADM alive (ret -EAGAIN). So the ADM takes the whole DAP set in band
  and still asks for more - it never accepts those module params on this
  COPP. Consistent with the null COPP topology: the DAP modules are not
  instantiated in it. See P618-106.

## P618-106 (COPP topology override for the PP experiment)

- Motivation: P618-105 - the complete DAP parameter set is delivered in
  band and the ADM still answers ENEEDMORE. Stock resolves a per-port COPP
  topology (evidence 6) so its COPP contains the MiSound modules; our
  routing hardcodes NULL_COPP_TOPOLOGY (0x10312).
- Change (single): new q6adm module parameter copp_topology (default 0).
  When set, q6adm_open uses it instead of the null topology; a failed open
  still retries with the null topology. The parameter resets on reboot.
- Hypothesis: with the MiSound COPP topology (0x1000a100, present in the
  ADSP registry) the DAP modules exist in the COPP, the open is accepted,
  and the in-band DAP block is no longer rejected with ENEEDMORE.
- Prediction: `echo 0x1000a100 > .../copp_topology`, then playback opens a
  COPP with topology 0x1000a100 (dmesg "copp topology override"), and the
  DAP block send gets a non-ENEEDMORE response; owner hears a change when
  toggling Dolby.
- Falsification: open rejected (falls back), or ENEEDMORE persists, or a
  wedge (not expected from a topology open).
- Result: PARTIAL - the override reaches the ADM open, but the DSP rejects
  it: `cmd = 0x1036a return error = 0x3` (ADSP_EUNSUPPORTED) for
  0x1000a100, 0x1000a101, 0x1000a106 and 0x10010315 (the default topology
  value). No wedge, no latch, and no COPP is created on failure, so this
  probe is cheap. The ADM does not accept a bare topology id from the
  parameter; stock must pass more state (endpoint params, module set) or a
  different id. The real per-port topology value has to come from parsing
  the calibration like stock does, not from guessing ids.





## P618-109 (PP calibration after matrix map; ENEEDMORE is an error)

- Evidence (stock vs port, packet level): DEVICE_OPEN_V8 (0x1036a) and
  SET_PP_PARAMS_V5 (0x10328) packets are byte-identical to stock (same hdr
  layout, mem_hdr at 0x14/0x18/0x1c, payload_size at 0x20, data at 0x24).
  Two behavioral differences: stock sends the audproc/persistent/audvol PP
  calibration from adm_matrix_map only AFTER MATRIX_MAP_ROUTINGS is
  acknowledged, and stock maps ADSP status 0x12 (ENEEDMORE) to -ENODATA
  without retrying. The port sent cal before the routing and treated 0x12
  as "send more".
- Change (single): q6adm_matrix_map sends the PP calibration after a
  successful matrix map response (outside adm->lock); ENEEDMORE maps to
  -ENODATA and the chunked debugfs sender stops on it.
- Hypothesis: the ADM rejects PP params sent before the stream routing
  exists; with the routing in place the DAP set is accepted.
- Prediction: during playback no ENEEDMORE for the DAP packet, and
  toggling Dolby changes the sound.
- Falsification: ENEEDMORE persists after the ack, or a wedge appears.
- Result: FAIL (wedge, reverted). The reordered PP send got NO response: the
  pstore console shows ADM copp cmd timedout (opcode 0x10328 rsp 0),
  ADM latched dead after copp cmd (status -110), no further ADM commands
  this boot, then a q6asm CMD timeout; the tablet hung with a long beep
  and was brought to fastboot by the owner. Compare P618-105: ENEEDMORE but
  no wedge. Sending the PP cal after the matrix map is worse on this
  firmware. The send placement was reverted; the stock -ENODATA mapping of
  ENEEDMORE stays (it only changes the returned errno). Follow-up: stock's
  adm_remap_and_send_cal_block may transform/filter the payload before
  sending, which our raw forward does not do - that is the next thing to
  decode, not another timing guess.

## P618-110 (v4l2 store deployed: VINTF, SELinux labels, allocator, safe mode)

- Goal: get the AOSP v4l2_codec2 HIDL store registered and serving
  c2.v4l2 components on the tablet.
- Deployment: a KSU module bind-mounts a VINTF manifest fragment and a
  seccomp policy shadow in post-fs-data, then starts the service at
  late_start (it needs /vendor/etc/seccomp_policy/
  android.hardware.media.c2-default-seccomp_policy, which this device does
  not ship, else it aborts in SetUpMinijail).
- Result: PARTIAL. The store registers (@1.0/1.1/1.2::IComponentStore/
  default all resolve to it), Codec2Client lists "default" "software", and
  lshal debug shows 11 components (c2.v4l2.avc/hevc/vp8/vp9 decoder/encoder,
  incl. secure variants - the AOSP filter plugin is not shipped, so the XML
  does not filter). Venus probes when the store enumerates /dev/video0
  ("non legacy binding"). No framework process has instantiated a c2.v4l2
  component yet.
- Findings:
  - hwservicemanager refuses HIDL services not declared in the VINTF
    manifest: "getTransport: Cannot find entry ... in either framework or
    device VINTF manifest". A manifest fragment may declare an interface
    instance at only ONE version: @1.0 and @1.2::IComponentStore/default in
    the same fragment yields "Conflicting FqInstance" and the whole device
    manifest becomes NULL, which hangs the boot (servicemanager fatal).
    The same instance at different versions in DIFFERENT fragments is
    accepted (vendor @1.0/software and framework @1.2/software already
    coexist).
  - Replacing the vendor @1.0/default declaration with @1.2/default lets
    the v4l2 store take the slot; the QTI store then loses its declaration
    and media.hwcodec no longer registers.
  - Bind-mount sources keep their own SELinux label: mounting
    shell_data_file files over /vendor/etc stalls early services. chcon
    u:object_r:vendor_configs_file:s0 on the source (files and directory)
    before mount.
  - Bootloop recovery (all confirmed on this tablet): during early boot
    press volume down 3 times within 5 s = KernelSU safe mode (all modules
    skipped; sensors etc. dead until the next normal boot); volume up 3
    times = fastbootd rescue. Volume up held at power-on = recovery, volume
    down = fastboot. Recovery adb (root, permissive) can mount /metadata but
    not /data (metadata-encrypted via dm-default-key; no keymaster there).
    pstore survives a hang but is overwritten by a recovery boot - read it
    first thing after a safe-mode boot.
  - The store becomes the platform allocator provider: CCodec::allocate
    calls SetPreferredCodec2ComponentStore(CreateFromService("default"))
    and C2PlatformAllocatorStoreImpl delegates createAllocator to it.
    V4L2PluginStore returns C2AllocatorGralloc for every id when
    libv4l2_codec2_vendor_allocator.so is absent, which breaks input buffer
    allocation for software decoders too ("start: cannot allocate memory at
    all", NO_MEMORY). Built the shim in CI (C2AllocatorIon for 0x10,
    gralloc otherwise) and preloaded it into the service via LD_PRELOAD.
  - Shim instrumentation (a file log inside CreateAllocator, CI build): the
    shim is NEVER called. V4L2PluginStore::createAllocator is not reached
    even while the store is the default instance, so the store is not the
    allocator source; the NO_MEMORY comes from the default platform path.
    With the store absent the same decoder allocates fine, so the store's
    presence still changes the outcome through an unknown mechanism. Open
    question for the next session: instrument the store itself (CI patch
    series) instead of the shim.


## P618-111 (v4l2 store: ion usage mapper, dual-fragment VINTF)

- Question: why do software decoders fail with NO_MEMORY only while the
  v4l2 store holds the HIDL "default" instance?
- Evidence (AOSP 17 sources, C2Store.cpp / C2AllocatorIon.cpp / CCodec.cpp):
  fetchIonAllocator() never asks the component store for an allocator. It
  creates C2AllocatorIon locally and installs a usage mapper whose
  config_sm() target is the preferred ("default") component store. Our
  store (ComponentStore in v4l2_codec2) answered C2_BAD_INDEX for
  C2StoreIonUsageInfo, so the mapper failed and every linear allocation
  failed. The vendor allocator shim is provably never called (shim.log
  instrumentation stayed empty), so it cannot help.
- Change 1: patch 0002-ion-usage-config.patch - config_sm answers
  C2StoreIonUsageInfo with heapMask ~0, flags 0, align 0 (the values AOSP's
  reference vendor service uses). CI green.
- Result 1: FAIL - NO_MEMORY persists. Reason: HIDL config_sm takes the
  params by value (const hidl_vec<C2Param>), so service-side field
  modifications never reach the client mapper; the client reads back
  heapMask=0 and ion_alloc fails. A HIDL store therefore cannot serve as
  the ion usage-mapper source with a nonzero heap mask.
- Change 2: keep the stock @1.0/default declaration and add @1.2/default in
  a separate device-manifest fragment (software proves the same instance at
  two versions across manifests is fine).
- Result 2: FAIL (bootloop, safe mode). pstore: "Cannot add manifest
  fragment /vendor/etc/vintf/manifest/c2_manifest_v4l2.xml: HAL
  android.hardware.media.c2 has a conflict: Conflicting FqInstance:
  @1.0::IComponentStore/default (from c2_manifest_vendor.xml) vs
  @1.2::IComponentStore/default (from c2_manifest_v4l2.xml)" -> NULL
  device manifest. The one-version rule is global across all device
  manifest fragments, so the v4l2 store and the QTI store can never be
  declared at the same time in HIDL.
- Consequence: a HIDL v4l2 store that is "default" always displaces the
  QTI allocator provider and always breaks linear allocation. Remaining
  clean paths: (a) the LineageOS AIDL fork of v4l2_codec2 registered as an
  AIDL IComponentStore (the AIDL matrix has a free vendor0_software
  instance), or (b) find a client-side way to keep the QTI @1.0/default as
  the allocator source while our components are still enumerated. The
  restored single-fragment configuration boots and serves 11 components
  again.


## P618-112 (v4l2 store: BLOB poolmask works around the ion usage mapper)

- Evidence: with the v4l2 store holding the HIDL default instance, the
  platform ion allocator installs a usage mapper from the store
  (C2Store.cpp). Our store answered querySupportedValues_sm (verified in
  logcat with an instrumented build) but config_sm was never reached, and
  every linear allocation failed. The vendor allocator shim is provably
  unused.
- Fix (property, no rebuild): set debug.stagefright.c2-poolmask=0xfc0000,
  the v4l2 documented mask for BLOB linear allocation. The BLOB allocator
  has no ion usage mapper, so the broken round trip is bypassed. Result:
  input block pool created with allocatorID 19 (BLOB) and the decoder
  starts; the local AVC test video plays with the v4l2 store active.
  Persisted in the module's service.sh.
- Still open: no c2.v4l2 component has been instantiated by the framework
  yet (ExoPlayer keeps selecting c2.android.*); 4K VP9 through
  c2.v4l2.vp9.decoder is unverified.


## P618-113 (v4l2 store: framework selection never reaches c2.v4l2)

- Evidence (logcat, MediaCodec-created components on the tablet):
  - VP9 sample: the player selects c2.qti.vp9.decoder first
    (allocate -> "Failed Create component: c2.qti.vp9.decoder, error=2"),
    then does not retry with the next decoder and falls back to a
    non-codec2 engine. c2.v4l2.vp9.decoder is never instantiated.
  - AVC: c2.android.avc.decoder is selected; c2.v4l2.avc.decoder never.
  - The vendor codec XML does not hide the QTI entries, and the v4l2
    entries do not appear to be selected even when mounted.
  - After killing media.hwcodec it respawns (init, class hal) and
    re-registers @1.0::IComponentStore/default, displacing the v4l2 store
    (hwservicemanager accepts it although the fragment declares
    @1.2/default - instance-name matching is version-insensitive for
    registration).
- The store itself serves 11 components (lshal debug) and Venus probes,
  so the remaining gap is codec selection/ranking inside the framework,
  not the store.
- Next: AIDL v4l2_codec2 (LineageOS fork) as an AIDL IComponentStore
  (vendor0_software instance is free in the matrix) is the structural fix
  the earlier research already pointed at; HIDL "default" cannot be shared
  with the QTI store.


## P618-114 (AIDL v4l2 codec2 service build)

- Goal: build the AIDL codec2 service (registers IComponentStore/default)
  so the platform ion usage mapper can finally get its params back and the
  QTI HIDL store never has to be displaced.
- Sources: LineageOS android_external_v4l2_codec2 lineage-24.0 provides the
  AIDL service (service/service.cpp); its rc runs as user media and its
  VINTF fragment declares AIDL IComponentStore/default.
- AIDL headers are generated locally with the SDK aidl compiler from the
  android-17.0.0_r2 interface sources and committed under
  scripts/v4l2-codec2/aidl-media-c2 (184 files) so CI is deterministic:
    aidl --lang=ndk --structured --stability=vintf --version=1 \
         -I<iface roots> -o <out> -h <out> <file>
  - --version=1 is required: without it the generated interfaces lack
    getInterfaceVersion() and the HAL utils do not compile.
  - Include roots: media/c2/aidl, common/aidl, graphics/common/aidl,
    media/bufferpool/aidl, common/fmq/aidl, frameworks/base core+graphics
    java, frameworks/native aidl/gui, plus a minimal
    android/os/ParcelFileDescriptor.aidl stub (nothing in AOSP 17 declares
    it anywhere we could find).
  - Only the import closure is generated; the framework types Surface /
  HardwareBuffer / ParcelFileDescriptor fail to generate headers but are
  never included by compiled code.
- build.sh integration: compiles the fork service.cpp, av hal/aidl,
  hal/aidl/inputsurface, hal/common, hal/plugin (minus FilterWrapperStub
  .cpp, which duplicates FilterWrapper.cpp symbols) and sfplugin/utils
  Codec2Mapper.cpp, links the generated AIDL cpp sources, and links
  libc2plugin_store.so plus device stubs.
- Other build findings:
  - The toolchain sysroot stops at API 36 (device is API 37):
    -D__ANDROID_UNAVAILABLE_SYMBOLS_ARE_WEAK__ makes the NDK gate the
    AImageReader / binder-ndk 36/37 declarations as weak instead of
    unavailable (-D__ANDROID_API__=37 does NOT work, the driver injects it).
  - Patch 0003 removes the store's HIDL-only
    InputBufferManager::setNotificationInterval call (V1_0 namespace, not
    present in the AIDL service).
  - Missing aconfig flag header: shim adds aidl_hal() = true.
- Runtime symbol resolution: out/v4l2-deploy/resolve_syms.py resolves EVERY
  undefined symbol of an ELF against the real device libraries (pulling
  DT_NEEDED libs over adb) so a whole set of load-time failures is visible
  at once instead of one per boot. Current state: swapping libandroid ->
  libmediandk (libandroid drags in libandroid_runtime/minikin/pdfium/
  sqlite, whose ICU symbols are only available with the i18n apex in the
  library path - use /apex/com.android.i18n/lib64 in LD_LIBRARY_PATH);
  CI build for the swap is in progress.
- Next steps: deploy the AIDL service + store, start it, check
  `service list | grep media.c2` (expect /default from ours), THEN set
  media.c2.hal.selection=aidl (setting it without an AIDL default store
  crashes mediaserver32), and run the local-video + NewPipe 4K tests with
  the codec trace.
- Tablet state: boots normally with pipa_v4l2_codec2 active; HIDL store
  runs at boot; local video plays.


## P618-115 (AIDL service loads; swcodec libstagefright_foundation shadowed /system)

- Goal: deploy the AIDL v4l2 codec2 service (7ca534a8b, libmediandk
  instead of libandroid) and start it on the tablet.
- resolve_syms.py reported libandroidicu.so as missing, but that was a
  checker bug: /apex cannot be globbed by the shell user (readdir is
  denied), so /apex/*/lib64 never matched. Added the exact path
  /apex/com.android.i18n/lib64 to DEVICE_DIRS: 0 unresolved symbols.
- First start failed at load time:
    cannot locate symbol _ZN7android12MetaDataBase13writeToParcelERNS_6ParcelE
    referenced by /system/lib64/libmedia.so
  Cause: LD_LIBRARY_PATH put /apex/com.android.media.swcodec/lib64 before
  /system/lib64, so the swcodec apex copy of libstagefright_foundation.so
  (252976 bytes, no MetaDataBase::writeToParcel) was loaded instead of the
  system copy (269456 bytes, defines it) that libmedia.so was built against.
- Fix: LD_LIBRARY_PATH=$D/lib64:/system/lib64:/vendor/lib64:
  /apex/com.android.media.swcodec/lib64:/apex/com.android.i18n/lib64 in
  start_aidl_svc.sh. Service then starts (pid alive, domain u:r:ksu:s0).

## P618-116 (AIDL /default was invisible: Codec2Client enumerates VINTF-declared instances only)

- With the service running and media.c2.hal.selection=aidl, codecs from our
  store were still not offered. In frameworks/av Codec2Client.cpp
  CacheServiceNames() (AIDL mode) calls AServiceManager_forEachDeclaredInstance(),
  i.e. only instances declared in a VINTF manifest are ever queried -
  servicemanager registration alone is not enough.
- servicemanager logged: "Could not find android.hardware.media.c2.
  IComponentStore/default in the VINTF manifest."
- Fix: added an AIDL <hal format="aidl"> IComponentStore/default declaration
  (version 1) to the module's c2_manifest_vendor.xml next to the HIDL
  declarations, rebooted. Then Codec2Client logs:
    Available Codec2 services: "default" "software"
  The device compatibility matrix allows default[0-9]* for AIDL, so the
  fragment validates and the tablet boots normally.

## P618-117 (store aborted in createInterface: debug/release RefCountedThreadSafe mismatch)

- The client listed all 11 c2.v4l2 components, then every interface creation
  killed the store:
    Check failed: in_dtor_. RefCountedThreadSafe object deleted without
    calling Release()  (libchrome_compat.cpp(21))
- Cause: the device libchrome.so is a release build (no in_dtor_ member),
  while the store was compiled with DCHECKs on, so our compat shim provided
  a debug ~RefCountedThreadSafeBase() that reads a field the device never
  sets. This is an ABI/config mismatch, not a real double free.
- Fix: compile the store with -DNDEBUG (DCHECK_IS_ON false), matching the
  platform's release semantics. After that createInterface succeeded for
  10 of 11 components (only c2.v4l2.vp9.encoder returns 22).

## P618-118 (base::Thread::task_runner() returned null - device libchrome vs r2 headers layout mismatch)

- After P618-117 the client could see the components, but starting
  c2.v4l2.vp9.decoder crashed the store with a null deref:
    #00 base::TaskRunner::PostTask
    #01 DecodeComponent::start()
- Logging proved: mDecoderThread.IsRunning()==1 but task_runner()==nullptr
  even after WaitUntilThreadStarted(). The device libchrome and the
  android-17.0.0_r2 headers used for the build disagree on the
  base::Thread/MessageLoop member layout, so the inline task_runner()
  accessor reads the wrong slot.
- Fix: new common/CodecMessageThread.{h,cpp} helper replacing base::Thread
  in DecodeComponent, EncodeComponent, VideoFramePool and V4L2DevicePoller.
  It runs a std::thread with a base::MessageLoop and only uses exported
  libchrome entry points (MessageLoop(Type), BindToCurrentThread via a
  subclass, ThreadTaskRunnerHandle::Get, RunLoop::Run/Quit).
- Status: patch 0005 ready and verified to apply on the r2 tree; CI run
  pending (runs 91-96 failed for build-side reasons, see P618-120).

## P618-119 (codec XML was unreadable for the codec list generator)

- Even with all interfaces created, c2.v4l2 never made it into the codec
  list. The generator process (mediacodeclist_generator, runs as the media
  user) logged:
    parsing /vendor/etc/media_codecs_c2.xml...
    unable to open media codecs configuration xml file
  followed by Codec2InfoBuilder "component 'c2.v4l2...' not found in xml".
- Cause: service.sh bind-mounts media_codecs_c2_v4l2.xml from /data without
  relabeling it; the file did not carry vendor_configs_file and the media
  domain could not read it (root/su could, so it went unnoticed).
- Fix: chcon u:object_r:vendor_configs_file:s0 on the source file before the
  bind mount (applied in service.sh and manually on the tablet).
  After that VLC chose c2.v4l2.vp9.decoder, CCodec loggged
  "Created component [c2.v4l2.vp9.decoder]", i.e. the v4l2 pipeline is
  finally selected and instantiated.

## P618-120 (CI notes: patch base tree, runner OOM)

- Patches must be generated against the tree CI builds,
  external/v4l2_codec2 at android-17.0.0_r2 - not against the LineageOS
  fork clone. A 0007 generated against the fork failed to apply in CI
  (DecodeComponent.cpp:34 context difference). The local r2 clone under
  Temp\kilo\aosp\v4l2_codec2 is now the reference; apply the whole series
  there before pushing.
- The single clang invocation compiling every store source was
  intermittently OOM-killed on the runner (log ends with "N warnings
  generated." and no error). build.sh now compiles each source to an
  object file and links afterwards.
- Replacing <base/threading/thread.h> in headers exposed missing direct
  includes (std::set users in VideoFramePool.h and V4L2Device.h). Add
  #include <set> where it is used instead of relying on thread.h.

## Current state (2026-12-21)

- AIDL /default store: registers and serves components; the v4l2 VP9
  decoder is selected by VLC/ExoPlayer on the tablet.
- Remaining blocker: the P618-118 CodecMessageThread fix has not been
  built/deployed yet; the last deployed store still crashes in
  DecodeComponent::start() at PostTask with a null task runner.
- Tablet boots normally; media.c2.hal.selection is currently hidl (the v4l2 module is disabled after the P618-121 cap).

## P618-121 (codec2 v4l2 decode bring-up: cap hit, software fallback)

Task: 4K hardware decode through the AIDL v4l2 store. Four CI builds were allowed
and all four were used, each after preflight (series applies at the r2 base;
full store+service compile with the r2 headers and NDK r28b).

- Build 1 (CI 97), 0005 include fixes: device aborted in
  CodecMessageThread::threadLoop -> base::MessageLoop::BindToCurrentThread
  (pthread_mutex_lock on a bogus mutex). Same class as P618-118: the device
  libchrome layout differs from the r2 headers (inline MessageLoop ctor here,
  out-of-line BindToCurrentThread there).
- Build 2 (CI 98), 0005 rewritten around CodecTaskRunner: our own
  SequencedTaskRunner implementation and loop on std::thread, no libchrome
  object state at all. Device aborted at startup on a seccomp SIGSYS for
  eventfd2 (the service installs its own minijail policy; the base policy
  lacks eventfd2). Added eventfd2: 1 to the extended policy (module + mounted
  shadow). The store then registered /default and stayed up.
- Build 3 (CI 99), 0006: input S_FMT now passes the driver minimum resolution
  instead of 0x0. vdec_s_fmt mirrors the OUTPUT size onto CAPTURE and clamps 0
  to the 8192x8192 maximum, so the Venus load check rejected STREAMON ("HW
  can't support this load"). Device: STREAMON passed; next failure was
  VIDIOC_G_FMT(CAPTURE) EINVAL before the first source change
  (vdec_check_src_change gate / 100 ms legacy wait).
- Build 4 (CI 100), 0007: move the SOURCE_CHANGE subscription after the
  initial output setup. Device: G_FMT still EINVAL (the legacy wait path
  fails regardless). Correct next fix: do not call G_FMT before the first
  source change, use the format cached from S_FMT
  (V4L2Queue::mCurrentFormat) instead.

Cap reached, fallback applied: the stock media_codecs_c2.xml is restored
(umount), media.c2.hal.selection=hidl and the pipa_v4l2_codec2 module is
disabled. 1080p H.264 plays on the software decoder (com.miui.video ~56% CPU,
first picture displayed, no crash). 4K is software-only/limited.

Note for the next attempt: a crashed decoder leaves the Venus core wedged
(REQBUFS returns EIO for every session); a reboot clears it.

## P618-122 (Dolby task: A already executed, B not achievable with available sources)

- Requested step A (one try: cal buffer via dma_alloc_coherent() on an
  apps_smmu device with the audio SID, 32-bit mask, ADD_TOPOLOGIES with that
  IOVA + mem_map_handle, packets matching 4.19) was already executed exactly
  as specified at P618-082: q6asm-dais (SID 0x1801), DMA_BIT_MASK(32), map
  accepted with IOVA 0xff5fe000, ADD sent - no ADM response, ADSP wedged,
  device rebooted. P618-083 and P618-090 later closed the path: 4.19's ADM
  consumes cal type 10 (the HAL never SETs it on this ROM), and the stock ROM
  never sends ADD_TOPOLOGIES at all. Not repeated: no untested variable is
  left and every attempt wedges the ADSP and forces a reboot. 0 of 3 CI
  builds used.
- Step B (software DAP): the DSP DAP send path is already disabled in the
  current tree (aacb296e4 revert; no ADD/PP sends). The SW DAP materials are
  the ROM's proprietary libswdap.so (capture/audio-research/dolby) with
  dax-default/dax.db - there is no source with redistribution rights in the
  workspace - and P618-077 already showed the HyperOS stack drives the SW
  DAP pregain to -2080 (bypass), so toggles cannot become audible without
  app/framework integration, not kernel changes.
- Device state after the reboot: vendor.dolby.hardware.dms@2.0-service is
  running and the MiSound effects UI works; Dolby/Xiaomi Sound toggles remain
  inaudible (unchanged from P618-095).

## P618-123 Step 0 (kernel decoder proven standalone on /dev/video0 - PASS)

Task: finish 4K hardware decode through the AIDL v4l2 codec2 store. Step 0
proves the kernel decoder on its own before any codec2 build.

Hypothesis: the Venus stateful decoder decodes 4K VP9 and 4K HEVC correctly
when driven with the documented stateful sequence; any earlier codec2 failure
is then a userspace (codec2) issue, not a kernel one.

Change: none on the device or the kernel. Two local tools were written:
- scripts/v4l2-codec2/step0/extract.py: demuxes WebM/VP9 and MP4 (HEVC,
  H.264) into access-unit records (magic PIPAFRM1, per-AU size/flags).
- scripts/v4l2-codec2/step0/v4l2dec.c: minimal stateful decoder client
  (S_FMT(OUTPUT) -> REQBUFS -> SUBSCRIBE SOURCE_CHANGE -> STREAMON(OUTPUT) ->
  feed -> SOURCE_CHANGE -> G_FMT(CAPTURE) -> REQBUFS/STREAMON(CAPTURE) ->
  dequeue/write). Cross-compiled with the local NDK r28c (windows-x86_64)
  for aarch64-linux-android35, run as `su -c "runcon u:r:su:s0 ..."` (the
  ksu shell has no caps and cannot open /dev/video0 O_RDWR; the su domain
  has full caps).

Expected: complete decode of every AU for 4K VP9 and 4K HEVC, with real pixel
content in the written frames.

Failure signal: STREAMON failure, firmware session error, stall before the
last AU, or all-zero frame content.

Result: PASS at the kernel level.

| stream | input | capture format | decoded | written |
|---|---|---|---|---|
| 1080p H.264 | 1800 AUs | 1920x1088 NV12, min 18 buf | 1801 (incl. LAST) | 5,640,192,000 B |
| 1080p VP9 | 1800 AUs | 1920x1088 NV12, min 11 buf | 1800 frames | 5,640,192,000 B |
| 4K HEVC | 900 AUs | 3840x2176 NV12, min 18 buf | 901 (incl. LAST) | 11,280,384,000 B, sha256 01eb0732... |
| 4K VP9 | 900 AUs | 3840x2176 NV12, min 11 buf | 977 bufs (some ERROR-flagged, concealed) | 11,280,384,000 B, sha256 a75765c6... |

- Frame content verified non-trivial (first 4 MiB of the 4K HEVC output: min
  24, max 255, mean 78.5, 100% non-zero).
- 4K S_FMT/STREAMON passes the Venus load check with the true resolution
  (3840x2160); G_FMT reports 3840x2176 (height aligned to 32).
- Two tool bugs were found and fixed while getting here: (a) v4l2_m2m_poll
  reports completed OUTPUT buffers as EPOLLOUT, not EPOLLIN
  (drivers/media/v4l2-core/v4l2-mem2mem.c:937-939), so the client must poll
  POLLIN|POLLOUT|POLLPRI; with only POLLIN the decoder starves after the
  capture queue goes idle (symptom: exactly 9 frames decoded, then silence);
  (b) an 8 MiB OUTPUT sizeimage with 8 buffers made VP9 START fail with
  HFI_ERR_SESSION_INSUFFICIENT_RESOURCES (event 0x1009); the driver-computed
  framesz (1.5 MiB at 1080p, 6 MiB at 4K) works.
- The Wedged-core note from P618-121 was not reproduced: sessions that ended
  in timeout did not prevent the next session from starting on this boot.
- Device: no partition, module or property was changed. Outputs were
  deleted after hashing (181G free).

Conclusion: the kernel decoder is fine. The remaining 4K blocker is in the
codec2/userspace sequence (Step 1). One caveat for Step 3: 4K VP9 produced
ERROR-flagged capture buffers (frame errors) that HEVC did not.


## P618-123 Step 1 build 1 (defer capture setup until SOURCE_CHANGE)

Hypothesis: the codec2 v4l2 decoder fails because V4L2Decoder::start() configures
the CAPTURE queue (VIDIOC_G_FMT, VIDIOC_G_CTRL MIN_BUFFERS_FOR_CAPTURE, S_FMT,
REQBUFS, STREAMON, initial EOS capture buffer) before the driver has sent
V4L2_EVENT_SOURCE_CHANGE; the venus driver answers EINVAL to G_FMT in that state
(P618-121 build 4). With the capture queue configured only when the event is
handled, decoding should proceed.

Change (patch 0008-defer-capture-setup-until-source-change.patch, v4l2/V4L2Decoder.{cpp,h}):
- subscribe V4L2_EVENT_SOURCE_CHANGE before the OUTPUT queue is started
  (right after the device open/capability check);
- remove setupInitialOutput()/setupMinimalOutputFormat(): no G_FMT, G_CTRL,
  S_FMT, REQBUFS or STREAMON on CAPTURE before the event;
- changeResolution() is the only place that configures CAPTURE: G_FMT,
  MIN_BUFFERS_FOR_CAPTURE, S_FMT, REQBUFS, STREAMON, VideoFramePool;
- the ARCVM "initial EOS buffer" is replaced by a boolean
  mFirstResolutionChangePending marker (same drain semantics: drain with no
  stream yet terminates early; drain before the event waits for the queue).
- In-stream resolution changes keep the previous behaviour: startOutputQueue()
  stops/drops the capture queue and reallocates at the new resolution.

Expected: c2.v4l2.vp9.decoder / avc decoder instantiate, the first keyframe
triggers SOURCE_CHANGE, capture buffers are allocated with the firmware minimum,
and decoded frames are returned to the framework (1080p H.264 first, then 1080p
VP9).

Failure signal: G_FMT still EINVAL, no SOURCE_CHANGE event after input, REQBUFS
CAPTURE EIO (wedged core), STREAMON CAPTURE error, or no capture buffers
returned after the event.

Preflight (local, before CI): series 0001-0008 applies at the r2 base
(git apply --check OK), full local build with the r2 headers + NDK r28b
(libc2plugin_store.so, HIDL service, AIDL service) succeeds.

Result: pending device test.


## P618-123 Step 2 (capture buffers/formats - partial: frames decode+display, display corrupted)

Hypothesis A: the framework's block pool hands IGBA (allocator 20) blocks and
VideoFramePool::getBufferIdFromGraphicBlock() has no case for it, so the pool
errors out with "unknown allocator ID: 20" and V4L2Decoder reports "Got nullptr
VideoFrame".
Change A: patch 0009-igba-block-id.patch - treat C2PlatformAllocatorStore::IGBA
like BUFFERQUEUE (identify the block by its dmabuf fd id).
Expected A: component decodes and displays frames.
Failure signal A: the same pool error / no capture buffers.
Result A: PASS. With 0008+0009 the decoder runs: SOURCE_CHANGE -> G_FMT
(1920x1088 NV12, 25 buffers) -> STREAMON(CAPTURE) -> frames through the pool and
out to the framework. The player shows the video (corrupted, see below).

Hypothesis B: gralloc pads the capture stride to 512 bytes (1920 -> 2048,
3840 -> 4096, measured with AHardwareBuffer under video usage) while Venus
writes VIDIOC_S_FMT bytesperline = ALIGN(width, 128) = 1920, so the display
samples sheared data (the "8 block" grid).
Change B: patch 0010-align-capture-stride.patch - S_FMT CAPTURE with
width = ALIGN(coded_width, 512).
Expected B: geometry matches the display.
Failure signal B: unchanged or differently corrupted picture.
Result B: FAIL (different corruption: 8 vertical blocks, negative colors with
red/green, ~70% of the screen black). Stride alignment alone is not enough.

Evidence gathered:
- The decoded capture buffer is verified correct NV12 with real picture
  content: Y at offset 0 (row continuity 3.3 at stride 1920 vs 18.6 at 2048),
  chroma interleaved at W*H, the rest zero (dumped from the store process).
- The surface buffers held by SurfaceFlinger (read through pidfd_getfd) contain
  the same coherent NV12 data.
- /sys/kernel/debug/dri state never shows a YUV plane for the video layer; only
  AB24/XB24 RGB planes are active, so the YUV data reaches the screen through a
  sampler/compositor stage whose assumed layout we have not matched yet.
- The HWC is drmhwc (drm-hwcomposer on the mainline MSM DRM driver), the
  composer service is vendor.qti.hardware.display.composer-service.
- With the v4l2 store not running, VLC falls back to its own software decoder
  and playback is fullscreen and correct.

Not yet explained: the 8-block grid + cyan/negative tint. Next candidates:
- Query the exact gralloc/mapper plane layout for the surface buffer (the
  store cannot map it: AHardwareBuffer_lockPlanes gives no CPU layout for
  composer usage and GraphicBufferMapper fails in the store's SELinux domain).
- Compare against a different player (com.miui.gallery) to separate app-side
  interpretation from the display path.
- Only then decide between matching the display layout or an internal copy.

Device state restored at the end of the attempt: module disabled again
(/data/adb/modules/pipa_v4l2_codec2/disable), media.c2.hal.selection=hidl,
v4l2 store stopped, media_codecs_c2.xml unmounted. CI builds used: 1 of 3
(run 50743461475, commit 510e8a853 = patch 0008).
## Mismatch table (Step 2, P618-123)

| field | decoder | gralloc | GPU import |
|---|---|---|---|
| width | 1920 (1080p) / 3840 (4K) coded | 1920 / 3840 (ALIGN coded_width, 512) = 2048 / 4096 | 1920 (from gralloc allocation) |
| height | 1088 (1080p) / 2176 (4K, Align32) | 1088 / 2176 (aligned) | 1088 / 2176 |
| Y stride | ALIGN(width, 128) = 1920 / 3840 | ALIGN(width, 512) = 2048 / 4096 | 7680 (AB24: width×4) |
| UV offset | W×H after Y plane | W×H after Y plane (same) | AB24 interleaved at W×H |
| format/fourcc | NV12 (0x3231564e) | AB24 (0x32324241) / RGB32 | AB24, stride 7680 |
| usage | — | 0x400900 (video+gpu+composer) | — |
| UBWC/compression | native Venus QC08C support | video usage: likely tiled/UBWC (not CPU-visible) | SF shows format 2 with mod=360287970189639681 (compressed) |

**Root cause**: The decoder writes NV12 with Y bytesperline = ALIGN(width,128) = 1920 (1080p) / 3840 (4K). Gralloc under ideo usage allocates with stride ALIGN(width,512) = 2048 / 4096 and format AB24/RGB32. The compositor/sampler assumes RGB32/AB24 layout but the buffer holds NV12 data, producing the 8-block grid + cyan/negative tint + half-black corruption. The decoded buffer is correct NV12; SurfaceFlinger holds the same NV12 data; drm_hwcomposer never programs a YUV plane — the GPU composites using its own sampling layout, which mismatches the NV12 layout.

**Fix (Step 2, CI build 2)**: Adjust V4L2 `setupOutputFormat` in `v4l2/V4L2Decoder.cpp` to set the capture buffer layout to match gralloc's plane layout exactly:

1. **Set bytesperline** = `ALIGN(coded_width, 512)` (1920→2048 for 1080p, 3840→4096 for 4K) instead of `ALIGN(width, 128)`. This makes the decoder write Y data with the same stride padding that gralloc uses.

2. **Set UV plane offset** = `coded_height × bytesperline` (i.e., after the full Y plane in memory). This ensures the UV plane starts at the correct position that gralloc expects.

3. **Set UV plane stride** = `bytesperline / 2` for interleaved NV12, or keep as-is for planar NV12. The key is that both Y and UV planes must have stride consistent with gralloc's `ALIGN(width, 512)` layout.

4. **Optional**: If the decoder supports it, also set the V4L2 output fourcc to NV12 (0x3231564e) since that's what the framework expects, but the critical fix is the bytesperline/offset, not the fourcc code itself.

**Expected result**: The decoder writes NV12 data with Y-stride = ALIGN(width,512) = 2048 (1080p) / 4096 (4K), and the UV plane at the correct offset. SurfaceFlinger now holds buffer content that the GPU sampler can interpret correctly as NV12, eliminating the 8-block grid + cyan/negative tint + half-black corruption.

**Test plan**: Test 1080p H.264 first, then 1080p VP9, then 4K HEVC and 4K VP9. All must display without corruption for 5 minutes minimum.

**If this fix doesn't work**: The blocker may be deeper in the GPU sampler registration, and the next attempt (build 3) should explore allocating buffers with usage flags that give a linear NV12 layout both sides agree on, or using an internal format conversion layer.

**Step 3 (reserved for build 3 only if Step 2 leaves one named, evidenced residual)**:
PASS = 4K VP9, 4K HEVC Main and 4K HEVC Main 10 display correctly for 5 minutes in two players, plus seek, pause and rotation; no corruption, crash or tombstone; CPU clearly below software decode (~56%); decoder releases cleanly; no idle drain afterwards.
On PASS: enable the hardware store permanently (codec XML + hal selection), keep software codecs as backup, update STATUS.md and BOOT_LOG.md.
At the cap: keep the fallback; document the mismatch table and the next fix.


## P618-124 (session recovery; corrected gralloc layout for decoder usage; poolmask regression)

Recovered state (device + local preflight tree):
- Module pipa_v4l2_codec2 is enabled and the AIDL service is running
  (pid 5421). media.c2.hal.selection=aidl.
- Module libc2plugin_store.so = 5bce08c4... = the 13:52 build that contains
  patches 0001-0010 plus the VideoFramePool layout-diag logging (same hash as
  /data/local/tmp/step0/ci/v4l2-out/libc2plugin_store.diag.so). So the 0010
  change has only ever run with the diag logging present.
- The broken 20:15 session set debug.stagefright.c2-poolmask=1507328
  (0x170000) at runtime. 0x170000 has the BLOB bit (0x80000) clear, so
  GetPreferredLinearAllocatorId() returns ION; with the v4l2 store active the
  ion usage-mapper round trip fails and c2.android.aac.decoder cannot start
  (the ExoPlayer "Decoder init failed: c2.android.aac.decoder" error the user
  reported). Restored to 0xfc0000 (the module service.sh value) and verified
  with getprop.
- media.c2.dmabuf.padding=512 is a runtime property (not persisted in
  service.sh). It only appends padding bytes to ION/DMABUF linear allocations
  (C2AllocatorIon.cpp:533, C2DmaBufAllocator.cpp:548) and has no effect on
  gralloc graphic buffers.
- The local preflight tree's v4l2/V4L2Decoder.cpp was overwritten with a
  19-line stub at 20:15 (by the broken session). The device binary is
  unaffected (built 13:52 from the real source). Reset/re-apply patches
  0001-0010 from the android-17.0.0_r2 base before any further local build.

Corrected gralloc measurements (AHardwareBuffer_allocate on device, format 35
= YCBCR_420_888, from the layoutprobe/stridegrid probes in out/p618-123):
- usage VIDEO_DECODER|GPU_SAMPLED|COMPOSER_OVERLAY (0x400900 - the decoder's
  actual usage): stride = width for 1920 (1920) and 3840 (3840);
  1080->1088, 1440->1472, 2048->2304, 2304->2304, 2560->2816, 4096->4096.
  lockPlanes reports 3 planes (Y, Cb, Cr), pixelStride 1/2/2.
- usage VIDEO_ENCODE|GPU_SAMPLED (0x10100 - what the previous strideprobe_vid
  used): stride = ALIGN(width, 512): 1920->2048, 3840->4096.
  => The mismatch table's "gralloc stride ALIGN(width,512)" row was measured
  with the encoder usage, not the decoder usage.
- format IMPLEMENTATION_DEFINED (0x22) with decoder usage: single RGBA plane,
  rowStride = width*4 (7680 for 1920, 15360 for 3840) = AB24.
- Consequence: patch 0010 (S_FMT width aligned to 512) is wrong for 1080p: it
  makes the decoder request a 2048-wide block, gralloc returns stride 2304,
  and Venus writes bytesperline = ALIGN(2048,128) = 2048 -> sheared rows.
  Without 0010, 1920->1920 and 3840->3840 already match. Revert 0010.

Real remaining mismatch (evidence):
- SurfaceFlinger dump (out/p618-123/sf2.txt, 13:42): the video layer
  SurfaceView[com.miui.video/...LocalPlayerActivity]#5 buffers are 1920x1088,
  usage 0x400900, req fmt 1 (RGBA_8888), fourcc/mod 875708993/0 = AB24, plane
  R/G/B/A stride 7680 bytes, size 8160 KiB. No YCbCr buffer appears in the
  SF buffer table.
- diag log (out/p618-123/test2.log:5362): "C2AllocatorGralloc: invalid layout:
  lockYCbCr (y=(null) cb=(null) cr=(null) ystride=0 cstride=0 chroma_step=0)"
  then "capture block 1920x1088: map failed err=14". The C2 block's gralloc
  metadata format is YCBCR_420_888 (the lockYCbCr branch is taken), but the
  underlying buffer cannot be locked as YCbCr.
- So the buffer allocated for the output surface is AB24/RGBA although the
  decoder requests YCBCR_420_888 (35), and the compositor/GPU samples it as
  RGBA. The decoded NV12 data itself is correct (verified earlier).

Next steps (in order):
1. Revert 0010 (setFormat(pixfmt, size, 0)) and rebuild 0001-0009 cleanly.
2. Instrument the AIDL HAL LegacyGraphicBufferAllocator/GraphicsTracker
   _allocate to log width/height/format/usage and the dequeued GraphicBuffer
   pixelFormat/stride/usage, plus the BufferQueue producer format, to find
   where the YCBCR_420_888 request becomes AB24. Candidates: the BLAST
   consumer's default format (RGBA_8888), a format override in the HAL/client
   path, or gralloc resolving YCBCR_420_888 to AB24 for this usage.
3. If the request reaches BufferQueue as 35 but gralloc still allocates AB24,
   try a different format/usage for the pool (e.g. IMPLEMENTATION_DEFINED
   with usage that yields linear NV12) and re-measure the SF buffer table.
4. Test 1080p H.264 first with the clean build.
No CI build was consumed this session (device probes only).


## P618-125 (BOOTLOOP root cause: v4l2 store must NOT run in u:r:su:s0)

Symptom: after the P618-124 build was installed and the service was restarted
in the su domain, the device entered a boot loop (system_server restarting on
every boot).

Root cause (confirmed from dropbox, read-only):
- /data/system/dropbox/system_server_native_crash@1797881307752.txt.gz and
  SYSTEM_TOMBSTONE@1797881307762.txt.gz, both at 2026-12-22 00:58:04:
  "Abort message: 'Check failed: mClient Failed to create Codec2Client to
  service "default". (Index = 0).'"
  backtrace: libcodec2_client.so Codec2Client::Cache::getClient() ->
  Cache::getTraits() -> __call_once -> libbase LogMessage abort.
  Thread: StorageManagerService, pid = system_server.
- system_server enumerates the Codec2 services during early boot
  (StorageManager/Media storage probing). It calls
  Codec2Client::CreateFromService("default"), which returns null, and
  libcodec2_client's CHECK aborts the whole process. system_server restarts,
  enumerates again, aborts again => boot loop.
- The "default" Codec2 service is our v4l2 store. It was started as
  "nohup setsid runcon u:r:su:s0 $BIN" in service.sh. A codec2 HAL running in
  the su domain is not servicemanager-visible/connectable to system_server
  under the platform sepolicy (the earlier ksu-domain launch was stable), so
  client creation fails and the CHECK fires.
- The su domain was only needed to open /dev/video0 (uid system, group camera,
  0660). Launching the whole service as su is the wrong fix: it makes the HAL
  unreachable and turns a decoder failure into a system_server boot loop.

Actions taken:
- Module disabled on device (touch /data/adb/modules/pipa_v4l2_codec2/disable)
  and service killed. Device booted normally afterwards, confirming the
  module was the trigger.
- service.sh restored to the previous ksu-domain launch semantics; the
  runcon edit is reverted and must not be reintroduced.
- Backup of the pre-edit script: service.sh.p618-124.bak on device.
- Diagnostic build (store e6bd0ab2 -> 25983816, patches 0001-0009, 0010
  reverted, "capture block hw" AHardwareBuffer format/stride log) is still
  installed; it runs fine (it decoded and logged) as long as the service runs
  in a domain system_server can reach.

Open items / next steps:
1. Re-enable the module with the original (ksu-domain) launch. Do NOT use
   runcon for the service.
2. Device access to /dev/video0 is the real constraint: if the ksu domain
   cannot open it, grant it via sepolicy (a proper vendor codec2 HAL domain
   or an allow rule for the camera_device chr_file), not by moving the whole
   service to su. Do not put a media HAL in su.
3. Then capture the "capture block hw" line for 1080p H.264 to see the
   requested format (YCBCR_420_888) vs the allocated AHWB format (AB24) and
   continue the P618-124 format fix.
4. Before any future restart of this service, verify the device still boots:
   a codec2 HAL that cannot be reached by system_server bricks the UI.


## P618-126 (bootloop fix shipped; gralloc ruled out as the AB24 cause)

Shipped and verified on device:
- post-fs-data.sh reordered so a broken policy can never declare a store that
  then fails to start (the exact P618-125 bootloop condition):
  1. build the seccomp shadow, 2. verify
  /vendor/etc/seccomp_policy/android.hardware.media.c2-default-seccomp_policy
  is non-empty *through* /vendor, 3. only then bind the VINTF fragment,
  4. set media.c2.hal.selection=aidl only if the bind is really in /proc/mounts.
  Any gate failure logs and exits without declaring the store.
- service.sh hard gate: refuses to start when the base seccomp policy is
  missing (aborting store + declared manifest = system_server CHECK abort loop).
  Launch stays in the ksu domain (no runcon; see P618-125).
- Backups on device: post-fs-data.sh.p618-126.bak, service.sh.p618-126.bak.
- Reboot test passed: boot_completed=1, bootanim stopped, system_server pid
  unchanged, no new system_server_native_crash, seccomp+vintf+codec XML all
  mounted, store alive, hal.selection=aidl, poolmask=0xfc0000.
- Component enumeration now works: dumpsys media.player lists
  c2.v4l2.avc/hevc/vp8/vp9.decoder (previously 0 v4l2 entries).
- Device enumeration is cached per process (V4L2Device::getDeviceInfosForType
  static sDeviceInfosCache), so a store started before /dev/video0 exists keeps
  an empty device list for its lifetime ("No devices supporting H264" while the
  node is fine). Restarting the store after boot clears it.

Decode status: 1080p H.264 plays on c2.v4l2.avc.decoder (Qin 154, Drop 0) and
the capture blocks are correct NV12: "capture block hw: req 1920x1088 fmt=35
usage=0x400000 -> ahwb 1920x1088 fmt=35 stride=1920 usage=0x400900".

Store-side pixel format pin (built, installed, sha 94da100a, NOT sufficient):
- DecodeInterface now also declares a const output pixel format:
  DefineParam(mOutputPixelFormat, C2_PARAMKEY_PIXEL_FORMAT)
      .withConstValue(new C2StreamPixelFormatInfo::output(0u, YCBCR_420_888))
  (member added to DecodeInterface.h). This did not change the display layer.

gralloc ruled out (fmtprobe, out/p618-123/fmtprobe.c, AHardwareBuffer_allocate
with the decoder usage 0x400900 / 0x400903):
- fmt=35 -> desc fmt=35, stride=1920, 3 planes (NV12), for 1080p and 3840x2176.
- fmt=1  -> desc fmt=1, stride=1920, 1 plane, rowStride 7680 bytes (AB24).
=> gralloc honors what it is asked for; it never turns YCBCR_420_888 into AB24.

Actual culprit location: the compositor-visible surface buffer is requested as
RGBA by someone upstream of gralloc. Both MIUI Video and VLC produce layers with
"req fmt:1, fourcc/mod:875708993/0, planes: R/G/B/A stride 7680 bytes,
size 8160 KiB (=1920*1088*4)". The codec2 client lives in the platform library
/system/lib64/libcodec2_client.so (confirmed via /proc/<pid>/maps), i.e. the
LegacyGraphicsTracker/CCodecBuffers path that calls
igbp->dequeueBuffer(w, h, format, usage) - not the v4l2 store and not
rebuildable with the current store-only NDK build.

Next step options:
1. Instrument/replace libcodec2_client.so (platform build) to log the format it
   passes to dequeueBuffer, or
2. Give the app a surface that is not RGBA (e.g. force the SurfaceView format),
   or
3. Check whether the BLAST consumer's default format wins over the producer's
   requested format, and whether that default is RGBA for this app.


## P618-127 (AB24 root cause localised to the platform client; no runtime knob)

The store and the HAL parameter plumbing are correct. From a fresh 1080p H.264
playback (logcat, pid = com.miui.video):

    D CCodec : int32_t android._color-format = 2135033992
    D CCodec : int32_t color-format          = 2130708361

- 2130708361 (0x7F000789) = COLOR_FormatSurface - what the app requests.
- 2135033992 (0x7F420888) = COLOR_FormatYUV420Flexible - what codec2 reports
  back through android._color-format, i.e. our v4l2 store advertises flexible
  YUV correctly (this is also what the P618-126 C2_PARAMKEY_PIXEL_FORMAT pin
  reinforced; it was already reporting YUV before the pin).

BufferQueue format precedence (native/libs/gui/BufferQueueProducer.cpp):
- dequeueBuffer():527   if (format == 0) format = mCore->mDefaultBufferFormat;
- doAllocate path :1705 allocFormat = format != 0 ? format : mCore->mDefaultBufferFormat;
=> An explicit non-zero format always wins; the consumer default only fills in
   when the caller passes 0. Our video layers show "req fmt:1", i.e. an explicit
   RGBA_8888 was requested by the producer, so setDefaultBufferFormat /
   BLASTBufferQueue::convertBufferFormat (TRANSPARENT/TRANSLUCENT->RGBA_8888,
   OPAQUE->RGBX_8888) cannot be the deciding factor.

Conclusion: the RGBA request comes from the platform codec2 client
(/system/lib64/libcodec2_client.so, the LegacyGraphicsTracker /
igbp->dequeueBuffer(w, h, format, usage) path) which is part of the MIUI system
image and not rebuildable with this store-only NDK build. There is NO runtime
property that overrides an explicit producer format at BufferQueue, so:
- fixing AB24 needs a platform-side change (patch/replace libcodec2_client.so),
  or
- a consumer that accepts YUV (GL/SurfaceTexture-based player) as a workaround.

Evidence collected in this session that stays valid:
- gralloc honours the request: AHardwareBuffer fmt=35 with decoder usage yields
  real NV12 (3 planes), fmt=1 yields AB24 (fmtprobe, out/p618-123/fmtprobe.c).
- allocator IDs: PLATFORM_START=0x10 => ION 16, GRALLOC 17, BUFFERQUEUE 18,
  BLOB 19, IGBA 20. Logs show input pool allocatorID 19 (BLOB, linear) and
  output pool allocatorID 18 (BUFFERQUEUE), so the output surface is the app's
  own queue, not a v4l2-allocated buffer.
- Decode itself is healthy: c2.v4l2.avc.decoder, Qin/Render steady, Drop 0,
  capture blocks NV12 at stride 1920 for 1080p.


## P618-128 (no YUV layer exists anywhere on this build; device facts)

Decisive measurement - every buffer format SurfaceFlinger knows about during
playback (`dumpsys SurfaceFlinger`, full dump):

    29  req fmt:1, fourcc/mod:875708993/0    (RGBA_8888 / AB24)
     2  req fmt:2, fourcc/mod:875709016/360287970189639681

There is not a single YCbCr layer on this device, at any resolution, from any
app. Combined with the code evidence:

- C2BqBuffer (BUFFERQUEUE pool) forwards the caller's format verbatim to
  dequeueBuffer (vndk/platform/C2BqBuffer.cpp:617-664 -> :423), so the HAL is
  not being silently converted.
- Our capture blocks are logged as fmt=35 with stride 1920, yet the layer that
  is actually composed is AB24 with stride 7680 (=1920*1088*4 for the 1088-row
  allocation), i.e. the composed buffers are not the blocks we decode into.

Interpretation: on this MIUI build the compositor only ever receives RGBA
buffers, so writing NV12 to the SurfaceView queue cannot display correctly. The
fix has to make RGBA (or an RGBA-converting path) appear on the composed queue,
either by a platform-side change in libcodec2_client.so / the graphics path, or
by an app-level GL conversion; a store-only change cannot do it.

Device/build facts for anyone continuing:
- ro.build.fingerprint Xiaomi/pipa/pipa:17/CP2A.260605.016/OS4.0.21.0.XBMCNXM:user/release-keys
- sdk 37, release 17
- /system/lib64/libcodec2_client.so 506904 bytes (platform, not rebuildable here)
- /system/lib64/libstagefright_foundation.so 269456 bytes
- module scripts versioned at scripts/v4l2-codec2/module/ (commit 0e5f1e8a0)

Reminder for future sessions: this repo's shell is PowerShell; `adb shell`
commands with quoting/sleeps must pass the correct tool timeout (a wrong
parameter name silently falls back to 120s and kills long scripts mid-run).


## P618-129 (PASS: hardware video decode displays correctly)

The AB24 display corruption is fixed. The fix was NOT the platform codec2
client: it was the venus driver.

Commit: a94f6fb45, cherry-picked from mengguizzz/pipa-mainline-ack6.18
(upstream 48273bcdae63eb58e575dabbcbd0358ac9fc3787), three hunks:
- helpers.c: dma_buf_end_cpu_access() in venus_helper_vb2_buf_prepare() for
  DMABUF buffers (DMA_TO_DEVICE on output, DMA_FROM_DEVICE on capture)
- vdec.c: only reset inst->crop when S_FMT targets OUTPUT_MPLANE, so a capture
  S_FMT no longer clobbers the firmware's crop
- vdec.c: release the session in vdec_close() when buffers were never queued

CI: pipa-build run 183 (51010935349) SUCCESS on a94f6fb45;
ci-output 67a736e04, Image sha256 2c8df7b5...c8ca7b7f5.

Deployed: repacked with magiskboot into the existing boot_b ramdisk
(mkboot keeps kernels uncompressed, so the embedded kernel hashes raw).
boot_b backup /data/local/tmp/boot_b_p618-129.img md5 b9e345d5...; write
verified (md5 3ad9e1ab...). Running kernel: "#1 SMP PREEMPT Tue Dec 22
08:34:05 UTC 2026", 6.18.68-android16-6-g3a452cfdd7ca-Elaina-4k.

Evidence of the fix (1080p H.264, com.miui.video, fullscreen):
- Before: SurfaceView layer "req fmt:1, fourcc/mod:875708993/0, planes:
  R/G/B/A ... stride:7680 bytes" = AB24 read as 4-byte rows over 1.5 B/px
  data -> 4x repeated columns, green/violet tint, black lower half.
- After:  "req fmt:842094169 (0x32315659 = YV12), usage 0x933, dataspace
  0x8810000, planes: Y 1920x1080 stride 1920 (2073600), Cb 960x540 stride 960
  (518400), Cr 960x540 stride 960 (518400)", size 3040 KiB.
- User confirmed: full-screen playback is correct.

Why the earlier theories were wrong (kept so they are not re-chased):
- gralloc was already ruled out by fmtprobe (fmt=35 -> real NV12 3 planes).
- The v4l2 store was already correct: capture blocks logged fmt=35 stride 1920,
  output pool allocatorID 18 = BUFFERQUEUE, input 19 = BLOB.
- C2BqBuffer forwards the requested format verbatim; BufferQueueProducer only
  applies mDefaultBufferFormat when the caller passes 0, which explained why
  store-side and property-level overrides did nothing. Those observations were
  accurate but not causal: the frames themselves were being prepared with stale
  CPU cache state / the wrong crop, so the compositor path downstream simply
  never received valid 4:2:0 content until the driver was fixed.

Consequences for queued work already in the repo:
- The self-hosted libcodec2_client patch (LegacyGraphicsTracker requesting
  YCBCR_420_888) and its workflow are NOT needed for this fix. Keep them as an
  unused, gated option (persist.pipa.codec2.surface_format defaults to 1, so if
  anyone ever builds it the behaviour change is opt-out). Do not spend a
  platform build on it unless a new defect appears.
- All of P618-127/P618-128's BufferQueue precedence analysis remains valid as
  background but is now superseded by this result.

Next: validate 4K (HEVC Main10 and VP9) with the same layer/format check, then
retire the diagnostic `capture block hw` log before any long-term build.


## P618-130 (4K: driver proven good, display surface is the defect; FIX NOT YET VERIFIED)

STATUS: the 4K fix is NOT confirmed. It has not been built or run on the device.
Do not close this entry until a user-observed NewPipe/MIUI playback of 4K looks
correct with `req fmt:35` on the video layer.

### 4K decode itself works

Direct driver test, bypassing codec2 entirely:

    /data/local/tmp/step0/v4l2dec /dev/video0 hevc 3840 2160 \
        /data/local/tmp/step0/4k_hevc.frames out.nv12
    RESULT: decoded=901 written=11280384000 bytes captured=3840x2176 NV12

901 frames of the exact 4K HEVC sample, NV12, padded height 2176
(12533760 = 3840*2176*1.5 per frame). So venus + the a94f6fb45 driver commit
handle this stream, and the sample is valid.

The store hardware-decodes too, confirmed with the counters added in this
session: `pipa-decode: output DQBUF #11490 ...` on `c2.v4l2.avc.decoder`, and
`c2.v4l2.hevc.decoder` reaching `Idle => Decoding` with 16 output buffers.

### What actually breaks the picture

Decoder output is real NV12, the compositor surface is RGBA:

    decoder:   bytesused = 1413120 for 1280x736  (= w*h*1.5)
    surface:   req fmt:1, planes R/G/B/A, stride:5120 (= 1280*4)
    ratio:     4x row-stride mismatch

Same 4x signature as the original P618-124 corruption, now on NewPipe's
SurfaceView instead of MIUI Video's. 1080p MIUI Video looked correct because
that path received a real YV12 surface (P618-129). The defect is per-client:
NewPipe and VLC request an RGBA surface, MIUI Video did not.

### Earlier false leads, for the record

- `No devices supporting HEVC for type: 0` was stale enumeration state in a
  long-lived store process, not a capability gap. With a restarted store the
  instrumentation shows `enum found /dev/video0 (type=0) fourccs: H264 VP80
  VP90 HEVC MPG2`, and 4K HEVC then decodes.
- VLC's 4K runs were AV1 (`dav1d-worker` threads, no AV1 hardware decoder on
  this build); the `c2.v4l2.vp9` configure there destructed immediately.
- NewPipe once negotiated 1280x736, so a "corrupted 4K" report was actually a
  720p-class session. Always confirm the negotiated size before drawing
  conclusions: `dumpsys media.metrics` width/height, and the layer w/h.

### The fix (built, NOT yet verified)

`scripts/v4l2-codec2/platform/patches/0001-legacy-graphics-tracker-yuv-surface.patch`
makes the platform codec2 client request `YCBCR_420_888` from the surface when
the client asks for `IMPLEMENTATION_DEFINED` or `RGBA_8888`, keeping the
original format and retrying once if that dequeue is rejected. Gated by
`persist.pipa.codec2.surface_format` (default 1; `0` restores stock).

Hardening done in this session, all validated locally:
- paths corrected to `frameworks/av/media/codec2/hal/client/` (the bare
  `av/media/codec2` prefix could never apply in a real tree)
- explicit `#include <ui/PixelFormat.h>` (the file used neither property_get nor
  any PIXEL_FORMAT_* constant before this change)
- `.gitattributes` pins `*.patch`/`*.sh` to LF so the build host gets a
  byte-exact patch
- workflow apply step no longer aborts under `set -e` when the reverse dry-run
  legitimately fails on a clean tree; it now distinguishes "not applied yet",
  "already applied", and real drift, and greps the patched file for
  `PIXEL_FORMAT_YCBCR_420_888` before spending build time. Exercised against a
  tree-shaped sandbox: clean apply rc=0, re-run rc=0, fallback hunk intact.

Commits: 9918f98a0 (paths), 5f8e65aad (include), 783611703 (workflow).

### Remaining work

1. Build on the self-hosted Android 17 runner (`libcodec2_client build`,
   labels self-hosted,linux,aosp17; needs AOSP_ROOT and AOSP_LUNCH).
2. Install `libcodec2client_yuv.zip` as a KernelSU module, reboot.
3. Verify on device: `dumpsys SurfaceFlinger | grep -A2 'SurfaceView.*Consumer'`
   must show `req fmt:35` (YCbCr) instead of `req fmt:1` with a width*4 stride,
   and 4K must look correct in NewPipe.
4. Only then mark 4K fixed and retire the `pipa-*` diagnostic logging.

## P618-131 (surface format is state-dependent: store restart breaks it, reboot fixes it)

STATUS: 4K is still NOT fixed. This is a reproducible instability, not a fix.

Reproduction, same app, same file, same binary (store sha 94da100a...):

| state | layer format | picture |
|---|---|---|
| after reboot | req fmt:842094169 (YV12), Y plane, stride:1920, 1920x1080 | correct |
| after pkill + relaunch of the v4l2 store | req fmt:1, R/G/B/A, stride:7680, 1920x1088 | 4 vertical bands, cyan/BW |

Two consecutive store restarts reproduced the broken state both times.
Rebooting restores the correct state.

Ruled out:
- decode path: the store emits true NV12 (bytesused=3133440 = 1920x1088x1.5) in both states
- store build: the P618-129-era binary (94da100a, no enum instrumentation) shows both states
- enumeration/mounting: broken state still lists c2.v4l2.avc/hevc/vp8/vp9 and mounts are identical
  (vintf=2 seccomp=2 xml=1, selection=aidl, poolmask=0xfc0000)
- the app: the same clip plays correctly after a reboot

Operational rule: DO NOT restart the v4l2 store without rebooting afterwards.
Every earlier "corrupted for no reason" observation had a manual store restart before it.

Next: test 4K on a clean boot with NO store restart, then the platform
libcodec2_client patch (P618-130), which removes this dependence on cached state.
## P618-132 (4K decode confirmed at 3840x2176; corruption is only the surface format)

NewPipe, clean boot, empty-cache fix installed (store sha 8c471054...), VP9 4K:

    decoder    c2.v4l2.vp9.decoder
    resolution 3840x2176
    output     bytesused=12533760  (= 3840*2176*1.5, exact NV12)
    surface    req fmt:1, R/G/B/A, stride:15360  (= 3840*4)
    frames     advancing (1740 -> 4290+ across sessions)

So 4K hardware decode is PROVEN WORKING at true 4K. The visible artefact is
purely the surface format: the compositor reads 4-byte pixels out of
1.5-byte-per-pixel rows, giving 4 vertical bands + cyan/BW. The ratio scales
with resolution (1280x736 -> stride 5120; 3840x2176 -> stride 15360), which is
exactly the signature of a stride mismatch and not a decode defect.

Also fixed this session (empty-cache self-heal, store sha 8c471054):
V4L2Device::getDeviceInfosForType cached an EMPTY device list when enumeration
first ran before the venus nodes existed, so every later request failed with
"No devices supporting H264/HEVC" for the life of the process. It now
re-enumerates instead of trusting an empty cache. That removed the
MediaCodec start failures (Failed to create V4L2Decoder, CodecException at
native_start) and is why 4K now plays at all.

Measurement note: the venus IRQ counter in /proc/interrupts reads static even
while decode is demonstrably running, so it is NOT a usable hardware-activity
signal on this kernel. Use the pipa-decode frame counters instead.

Remaining and only blocker: build the platform patch
(scripts/v4l2-codec2/platform/patches/0001-legacy-graphics-tracker-yuv-surface.patch)
on the self-hosted Android 17 runner. Nothing in the kernel, driver, or v4l2
store can change the surface format the platform client requests.


## P618-133 (store-side surface work exhausted; codec list verified good)

Two store-side attempts to make clients negotiate a YCbCr surface both failed,
and the reason is now understood rather than assumed:

1. raw.pixel-format const pin (C2_PARAMKEY_PIXEL_FORMAT, YCBCR_420_888) - no change.
2. Multi-value declaration advertising YCBCR_420_888 AND IMPLEMENTATION_DEFINED
   via .withFields({C2F(mOutputPixelFormat, value).oneOf({pixelFormats})}),
   matching the software VP9/AV1 decoders - also no change.
   Store sha 109fc65e, installed and rebooted.

Measured after (2), NewPipe: the layer stayed "req fmt:1, R/G/B/A, stride:3584"
for an 864x480 stream (stride = 896*4). The client keeps requesting RGBA whatever
the store advertises. This matches P618-127: LegacyGraphicsTracker passes its own
format into dequeueBuffer, and BufferQueueProducer only substitutes
mDefaultBufferFormat when that format is 0.

Verified NOT broken, so no scheduling change is needed:
- live codec list contains c2.v4l2.avc/hevc/vp8/vp9.decoder (count 8)
- owner labels: 4 x codec2::default, 33 x codec2::software
- 2160/3840 capability present in the list
- android.hardware.media.c2.IComponentStore/default registered (id 45)

The boot-time mediacodeclist_generator warning ("Tried to start aidl service
IComponentStore/default as a lazy service, but was unable to") appears because the
generator polls before service.sh starts the store at roughly boot_completed+6s.
It re-enumerates and resolves later: the store becomes the default owner. Starting
the store earlier from post-fs-data.sh is therefore NOT required, and was dropped
as an optimisation with no evidence behind it.

Also observed: NewPipe repeatedly negotiated 720p/480p (1280x720, 864x480) instead
of 2160p, so several "4K is broken" reports were really low-resolution sessions.
Always confirm the negotiated size from media.metrics and the layer w/h first.

Remaining and only fix for the display corruption: the platform
libcodec2_client.so patch (P618-130), which needs the self-hosted Android 17
runner. Store, kernel and driver work is complete.
