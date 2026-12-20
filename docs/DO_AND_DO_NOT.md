# DO / DO NOT for porting pipa to a newer kernel

Distilled from the Qualcomm-4.19 -> mainline-6.18 port (`pipa-kernel-6.18/docs/BOOT_LOG.md`, entries P618-xxx) and the earlier 6.12 port (`docs/BOOT_LOG.md`, ATT entries). Every rule below is backed by an incident in those logs, the ADM ground-truth doc or the video research doc. "Newer kernel" is assumed to be Linux 7-class: expect the same failure classes again.

## 1. Research before porting

1. **Verify the identity of every reference tree or image before comparing.**
   Why: P618-031 - `_ref/ksrc_exact` turned out to be ACK 6.12/6.18 lineage, not 4.19, so two "4.19 vs 6.18" reports had compared 6.18 with itself; P618-057 - `mengguizzz_boot.img` is 6.12.119, not 4.19.
   Do instead: print the version string/provenance of each reference and record it in the doc before drawing conclusions.

2. **Tag every claim VERIFIED, INFERRED/LIKELY or UNKNOWN.**
   Why: P618-021 ("Hypothesis (LIKELY)", root cause "UNPROVEN"), P618-028 (exact KGSL defect UNPROVEN), ADM_TOPOLOGY_GROUND_TRUTH (PROVEN/INFERRED labels).
   Do instead: keep the tag on the sentence and never let a hypothesis become "the cause" in a later summary without new evidence.

3. **Search upstream and GitHub for an existing fix before porting a 4.19 feature.**
   Why: owner directive recorded in VIDEO_HW_DECODE_RESEARCH; P618-075 - upstream had reached the same S24_3LE word-size conclusion with a 6-patch series; the video research ranked the AOSP `v4l2_codec2` route (days) above an msm_vidc port (2-4 months).
   Do instead: publish the research in `docs/` first, then implement the smallest option it ranks.

4. **Port only behavior the stock stack actually exercises.**
   Why: P618-090 - stock ADM never sends `ADM_CMD_ADD_TOPOLOGIES` and the type-39 container is audproc calibration; the port's ADD path was the direct cause of every ADM wedge (P618-082/084/089); P618-092 removed it and booted clean.
   Do instead: prove each ported path against stock logs or binary evidence and delete paths with no stock consumer.

5. **Do binary analysis of the closed-source vendor stack and cross-check it with an independent data source.**
   Why: ADM_TOPOLOGY_GROUND_TRUTH - `audio_q6.ko` is not stripped (`.symtab` names are ground truth), `libacdbloader.so` disassembly explains the cal-type flow, and the 5556-byte type-39 container was matched byte-for-byte against DATAPOOL blob 0x87ec in `Forte_Global_cal.acdb`.
   Do instead: cite function offsets, the artifact hash and the independent parse in the doc.

6. **Do not treat an "opcode absent" literal scan or a strings hit as proof.**
   Why: ADM doc P618-107 correction - the movz/movk scan missed `adm_open` computing 0x10335 by addition; P618-034 - vendor strings listed syncobj ioctls but the stuck timestamp was later explained by a failed `gpu_command` submit (P618-037/038).
   Do instead: trace the real code path (kprobe or disassembly) before concluding.

7. **Recover stock values from official artifacts instead of guessing.**
   Why: P618-071/074 took TDM settings from the official vendor_boot DTB and stock mixer paths; the ADM doc used official HyperOS images.
   Do instead: extract from the stock image and record the file and hash.

## 2. Build & CI

1. **Read the full build log to the first real error before pushing a fix, and pin the toolchain the tree needs.**
   Why: P618-004 (bindgen 0.69.4 lacked `--with-attribute-custom-enum`; pinned 0.72.0 + rustfmt 1.83), P618-005 (firmware dir outside the tree), P618-008 (dwarves 1.25 cannot encode this kernel's BTF), P618-009 (module staging, dirty "+").
   Do instead: fix the named cause, not a guessed one; disable a CI blocker only reversibly and document it (P618-008).

2. **Run an offline include-closure check instead of one CI run per missing header.**
   Why: VIDEO_HW_DECODE_RESEARCH - after many one-error-per-run iterations, a recursive resolver over every compiled `.cpp` found all missing include roots in a single pass.
   Do instead: sparse-clone the headers locally, resolve the closure, then dispatch CI.

3. **Change one thing per build and state the prediction and falsification first.**
   Why: owner directive; P618-039/040 - a single KGSL size clamp fixed the -EFAULT and the Control Center hang; P618-082 - one change, and its compile error was fixable from the log alone.
   Do instead: keep unrelated cleanups out of the experiment build.

4. **Keep release-string and module-staging hygiene.**
   Why: P618-009 - a dirty "+" would not match the flashed kernel's vermagic and would block vendor modules; the staging script copied modules by basename while `modules.dep` uses subdirectories (same bug class as 6.12 ATT171).
   Do instead: export `LOCALVERSION=` and copy modules from their `modules.dep` relative path.

5. **Use the same toolchain (LLVM=1) for every make invocation, including modules_install/strip.**
   Why: 6.12 ATT170 - host binutils strip could not read an arm64 module; LLVM=1 fixed it.
   Do instead: pass the identical toolchain flags to build, install and strip.

6. **Verify artifact hashes against SHA256SUMS and the running config against the artifact config.**
   Why: P618-010 (112/114 verified; the two mismatches were only CRLF checkout), P618-015 (running `/proc/config.gz` equals `ci-out/pipa.config`, 0 differences).
   Do instead: hash before flashing and diff configs after booting.

7. **Verify the kernel embedded in a repacked boot image before flashing it.**
   Why: P618-040 - the first repack wrote the kernel before magiskboot unpack overwrote it, so the flash still ran the old kernel (uname unchanged).
   Do instead: unpack the repacked image and compare the kernel hash with the CI Image.

8. **Never claim a result from a failed run.**
   Why: 6.12 ATT78 - the first touch-resume patch failed to compile; "no result was claimed from the failed run", and the fixed build was tested instead.
   Do instead: label the run failed, fix, rebuild, retest.

9. **Pin AOSP headers and HAL sources to the device's platform release, not `main`.**
   Why: the Android 17 tablet (build `CP2A.260605.016`) exports `C2PlatformAllocatorDescV2` and the `std::__1` libc++ ABI, while AOSP `main` had renamed the type and the NDK libc++ uses `std::__ndk1`; runtime load failed with "cannot locate symbol C2InterfaceHelper::config" and missing typeinfo until every clone was pinned to `android-17.0.0_r2`.
   Do instead: read the device fingerprint, pick the matching release tag, and use the same tag for every AOSP clone and the HAL source.

10. **Verify binary artifacts after any copy or redirection.**
    Why: extracting a `.so` with `git show ... > file` under PowerShell 5.1 wrote UTF-16 (FF FE BOM) and destroyed the ELF, and a pushed `.wav` on the device was all-zero despite a "1 file pushed" message.
    Do instead: use `cmd /c` redirection or a byte-preserving API, then check the magic (`7F 45 4C 46`) and a hash on both ends.

## 3. Flashing & booting

1. **Never roll back to the 4.19 kernel; fix forward on the newer kernel.**
   Why: owner policy for the whole 6.18 goal ("No rollbacks on this goal", BOOT_LOG header) and the recorded owner directive in VIDEO_HW_DECODE_RESEARCH.
   Do instead: keep a previous *6.18* boot image as recovery, never a 4.19 image.

2. **On a bootloop, read pstore/ramoops through adb (recovery) first; restore a backup boot only if the log cannot be read.**
   Why: owner directive; P618-056 - the panic log was lost because the recovery/boot session overwrote ramoops before it was read.
   Do instead: capture pstore, decode it, and only then decide whether to restore.

3. **Back up the target partition, keep the previous boot as recovery, and target slot B only.**
   Why: P618-032 (recovery image = previous boot_b, hash kept), P618-082 (`boot_b_backup.img`, 201326592 B, hash recorded), P618-040 ("slot B only").
   Do instead: verify the backup against the device before writing anything.

4. **Hash-verify the image before writing, read it back after writing, and check labels of rebuilt images.**
   Why: P618-082 (dd readback equals source hash); 6.12 ATT76 (an image whose root was labeled `shell_data_file` bootlooped: apexd-bootstrap "Permission denied"); 6.12 v6 entry (a failed flash of an empty vendor image left it zero-length in super metadata -> init fatal reboot).
   Do instead: readback + fsck/label check; never write an unverified image.

5. **Use fastbootd for logical partitions and expect resizing.**
   Why: 6.12 ATT86 - fastbootd flashes vendor_b directly; P618-018 - fastbootd shrank vendor_b to the image size, so rolling back needs it to grow again (group has free space).
   Do instead: check group free space and the partition size before a rollback.

6. **Put DSP/GPU firmware in /vendor/firmware with the `firmware_file` label, not only in the ramdisk.**
   Why: P618-010 - after Android pivot_root there is no `/lib`, so initramfs firmware is gone before remoteproc starts; P618-011 - firmware_class.path failed -13 until the files were labeled `firmware_file`; P618-018/019 made it persistent in the vendor image plus a late start script.
   Do instead: edit the vendor image (erofs rebuild), then verify after a reboot.

7. **Do not flash a rebuilt DTB into vendor_boot as a routine step.**
   Why: P618-056 - the rebuilt DTB caused a MI-logo bootloop and was rolled back; P618-057 - it looped again and the reason stayed UNPROVEN because ramoops had been overwritten.
   Do instead: change things in the driver where possible (P618-065 driver-side FE expansion).

8. **Do not kill or restart display HALs or the composer; reboot instead.**
   Why: P618-003 - MIUI abnormal-killer reboots on composer exit; 6.12 ATT49 - restarting only the composer under a live SF caused a composer/SF/system_server crash cascade.
   Do instead: `adb reboot`, or fix the HAL.

9. **Do not hand-seed module/overlay images; use the supported install flow.**
   Why: P618-046 - seeding the meta-overlayfs image by hand caused a boot failure (recovered through early adbd); P618-051 - the supported ksud/metainstall flow applied the /product overlay and verified 144 Hz.
   Do instead: install through ksud and verify the mount after reboot (P618-045/047 show overlays that silently were not applied).

## 4. Bootloop / crash triage

1. **Capture pstore before the next boot; it is the only persistent crash record.**
   Why: P618-056, P618-082 ("no pstore record of that boot survived"), P618-092 (pstore pulled before the next reboot showed the ADM timeout + watchdog).
   Do instead: pull `/sys/fs/pstore` (or read it via the root probe) immediately after the failure.

2. **Distinguish a kernel panic from a userspace/init reboot before debugging the kernel.**
   Why: P618-006 - the fastboot drop was the framework's abnormal-killer reboot after a composer pkill (`reboot=panic_warm`), not a kernel crash; P618-041 - SystemUI restarted every ~3.5 s (MiPalette) while uptime kept increasing and no kernel error existed; P618-100 - init reboot after the ADM latch. A USB/fastboot drop is also a reboot until proven otherwise (P618-082: adb lost at ~40 s, uptime reset).
   Do instead: check uptime continuity, boot reason and pstore text first.

3. **For intermittent hangs, capture a snapshot on the trigger with a large buffer instead of a long trace.**
   Why: P618-029 - a 90 s kgsl trace wrapped before the stuck wait; P618-030/034 - the snapshot-on-event script captured ctx=8 ts=38236 that was never submitted.
   Do instead: enable only the relevant events, trigger on `am_anr`/input timeout, dump immediately.

4. **Before a DSP experiment that can wedge, add a dead latch, an event ring and a runtime gate (module param default off).**
   Why: P618-091 - the latch + emergency dump preserved the trail in pstore ("ADM latched dead after Add topologies"); P618-100 - `send_pp_cal=0` made boot deterministic after a boot-looping PP send.
   Do instead: make the dangerous path opt-in and its evidence readable from pstore.

5. **Verify which kernel is actually running before attributing a measurement to a change.**
   Why: P618-040 (uname unchanged after a bad repack), P618-015 (running Image hash equals ci-out/Image and the published ci-output blob).
   Do instead: compare `uname -v` and the Image hash after every flash.

6. **Do not conclude from one symptom; reproduce it or say it did not reproduce.**
   Why: P618-027 (flicker did not reproduce in the ftrace capture), P618-030 (ANR did not reproduce in two 150 s runs), P618-021/022 (presentOrValidate errors intermittent).
   Do instead: keep the tooling ready and report non-reproduction honestly.

## 5. Subsystem specifics

1. **DSP audio: never invent ADM commands - reproduce the stock sequence (COPP open with the topology the cal/userspace stack supplies).**
   Why: P618-079/080/082/084/089/091 - every `ADD_TOPOLOGIES` attempt wedged the ADM; P618-090 - stock never sends it; P618-106 - the DSP rejects a bare topology id passed from a module parameter (0x1000a100/101/106/0x10010315 all ADSP_EUNSUPPORTED).
   Do instead: drive q6adm from the calibration the HAL actually sets and keep a default-topology retry so sound is never lost.

2. **Calibration/PP/topology: cross-check every opcode, field layout and transport size against the stock 4.19 header/module.**
   Why: P618-086 - `ADM_CMD_SET_PP_PARAMS_V5` was 0x10316 (a topology-id constant) instead of 0x10328; P618-085 - wrong field order plus an extra field; P618-083 - the 4624-byte audproc send failed with -22 because it exceeded the APR/rpmsg size (4.19 sends it out-of-band); P618-109 - after fixes the packets are byte-identical to stock.
   Do instead: byte-compare the built packet with the stock layout and check its size against the transport limit before sending.

3. **Treat ADSP status 0x12 (ENEEDMORE) as an error and stop; do not retry it.**
   Why: P618-105 - the whole DAP set was sent in band and every packet got 0x12; P618-109 - stock maps 0x12 to -ENODATA without retrying.
   Do instead: map to -ENODATA and change the parameter set, not the send loop.

4. **Do not use the ADM shared-memory PP path until it is explained; in-band sends prove the payload.**
   Why: P618-100/103 - the 1132-byte block answers ENEEDMORE in band but wedges the ADM through the shared-memory path (map handle 0xb1057aa8, then timeout + latch).
   Do instead: bisect the records in band and keep the shared-memory send gated off.

5. **Dump stored calibration blocks read-only and validate them offline before another DSP send.**
   Why: P618-097 - `/sys/kernel/debug/q6cal_blocks` recovered the real 4624/1132/5556-byte blocks and their V3 header records; P618-093/094 showed one wrong interpretation cost a boot.
   Do instead: mount debugfs, parse the dump and compare it with the ACDB parse first.

6. **q6asm: keep every FE format the HAL opens (S24_3LE) and carry the sample word size in the media-format V4/V5 block.**
   Why: P618-073 - removing S24_3LE made every PCM open fail (HAL does not fall back); P618-075/076 - V2 has no word-size field, so a 24-bit packed stream played 4/3 too fast until V4/V5 with `sample_word_size`.
   Do instead: match 4.19's format advertisement and word-size derivation.

7. **TDM: match the stock port config (4 slots, 4 channels, 32-bit, invert/delay) and skip parameters the firmware rejects.**
   Why: P618-067 (forwarded ctrl fields caused ADSP_EBADPARM), P618-071 (slot mapping rejected; port starts without it), P618-072 (amps latch 4 slots - static with only 2), P618-074 (stock values made the four-tone test clean).
   Do instead: recover stock values from the official DTB/mixer paths and bisect each parameter.

8. **Check module vermagic against the running kernel before insmod, and keep /vendor/lib/modules in sync with the kernel.**
   Why: P618-012 - the vendor modules were 6.12 ("Exec format error" on 6.18); P618-020 - matching 6.18 modules loaded and created /dev/video0/1; P618-018 removed the 6.12-only modules from the vendor image.
   Do instead: `grep -a vermagic` and load only modules built for the exact release.

9. **Video: do not shim device nodes for the vendor Codec2 HAL; use a mainline-friendly C2 front-end (v4l2_codec2) or port msm_vidc deliberately.**
   Why: P618-026 - /dev/video32/33 symlinks still left the HAL never opening any V4L2 node; VIDEO_HW_DECODE_RESEARCH - the HAL needs the msm_vidc ABI (USERPTR in `reserved[]`, 26 private controls, 8 private events). Module load alone is not function: P618-020/044 show loaded venus modules with a still-failing codec.
   Do instead: follow the video research plan (v4l2_codec2 store/service cross-build, offline include closure, KSU deployment with rollback). Prefer the community-proven setup: LineageOS mainline ships v4l2_codec2 on sm8550/sm8750 and switched it to the AIDL HAL in LineageOS/android_external_v4l2_codec2 (lineage-24.0); the Android 17 framework is AIDL codec2. Pin the HAL and header sources to the device release tag.

10. **Display: disable the simple-framebuffer node and CONFIG_DRM_SIMPLEDRM so msm_drm owns card0, and do not treat early DSI read failures as a panel defect.**
    Why: P618-002/010 - simpledrm took card0 and drm_hwcomposer showed a 1024x768 dummy until both were disabled; P618-003 - the -11 was the touch follower retrying after ENODATA reads, and the same reads succeeded at 154 s.
    Do instead: check /dev/dri ownership and the SF activeMode after every display change, and check whether early read errors self-resolve.

11. **GPU/KGSL: read the steady-state tracepoints and port the 0x50e protection predicate instead of skipping blindly.**
    Why: P618-006 (CP protected-mode error addr=0x50e), P618-013 (pipa-pt-executed hw==expected, idle=0 after the fix), 6.12 ATT67/68/178 (the SRAM-init skip is correct only because the protect table covers 0x50e).
    Do instead: verify hw==expected and idle=0, then apply the guarded predicate.

12. **GPU/vendor ABI: clamp user list sizes to the kernel struct size in the 6.18 `copy_struct_from_user` parsers.**
    Why: P618-038/040 - the vendor submits 32-byte-stride IB descriptors; 6.18 read and zero-checked the tail and returned -EFAULT, the timestamp was never queued, and RenderThread ANR'd forever in waittimestamp.
    Do instead: `size = min(size, sizeof(obj))` for cmdlist/memlist/synclist, as 4.19's `kgsl_copy_from_user` effectively did.

## 6. Evidence & docs

1. **Follow the BOOT_LOG format: numbered entry, hypothesis, change, CI run/ci-output id, Image SHA-256, prediction, falsification, verdict, and "no kernel change/no flash/no data wipe" when true.**
   Why: P618-082/085 are the template (prediction + falsification recorded before the build); entries without it (P618-093/094) needed later corrections.
   Do instead: write the entry before the experiment and fill in the result after.

2. **Record a correction explicitly and keep it visible.**
   Why: P618-031 CORRECTION (reference tree identity), P618-094 correction (which ADM command timed out), P618-107 correction (literal-scan absence).
   Do instead: mark "CORRECTION to P618-xxx", state the old claim, the new evidence and the lesson.

3. **Never mark PASS without on-device verification; use NOT TESTED and state non-reproduction.**
   Why: P618-020 ("NOT TESTED" for the new create_static path), P618-085/086 ("Result: PENDING"), P618-027/030 (did not reproduce).
   Do instead: separate "built" from "verified on device".

4. **Keep ground-truth docs with exact artifact paths and SHA-256.**
   Why: ADM_TOPOLOGY_GROUND_TRUTH lists `audio_q6.ko`, `libacdbloader.so` and `Forte_Global_cal.acdb` with hashes so the analysis is reproducible; VIDEO_HW_DECODE_RESEARCH cites `/dev/video*` maps and log files.
   Do instead: hash every artifact a conclusion depends on.

5. **Record owner-reported facts as owner statements, not measurements.**
   Why: P618-050 - the owner corrected an earlier conclusion ("the 144 Hz entry was visible on the same ROM with 4.19"); P618-028 records owner context separately from the ANR trace.
   Do instead: attribute it ("owner reports") and then verify what can be verified.

## General hygiene

1. **Check clock domains before correlating traces with wall-clock events.**
   Why: P618-027 - ftrace uses the monotonic clock while /proc/uptime is boottime (~299 s offset after suspend), so an uncorrected mapping is wrong.
   Do instead: record the offset at capture time.

2. **Verify the probe actually registered and ran before trusting zero hits.**
   Why: P618-098 - probing /vendor/lib64 first gave no hits because audioserver is 32-bit; P618-033 - the snapshot script was frozen (device suspend) with zero KGSL events.
   Do instead: check the probe's own event count/registration first.

3. **Verify that a module, overlay or setting is actually applied before crediting it.**
   Why: P618-045/046/047 - KSU module overlays partially did not mount (/product), meta-overlayfs was empty, and one module was ineffective on this kernel; P618-051 only then proved the supported flow.
   Do instead: mount/`getprop`/hash check after reboot.
