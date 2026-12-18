# Root-cause synthesis and step-by-step fix plan

Date: 2026-12-18.
Companion reports: `419_VS_618_KERNEL_COMPARISON.md`, `COCO_ROM_419_COMPAT_MATRIX.md`.
Rules in force: one isolated change at a time, hypothesis + evidence before every change,
hash-verified artifacts, slot B only, backups kept, userdata never wiped, no broad
access-control or SELinux bypasses.

## 1. Symptom -> root-cause candidates

| Symptom | Ranked candidates | Confidence | Key evidence |
|---|---|---|---|
| Icon jitter / scattered icons | (a) 120 Hz budget edge with CTL-flush completion; (b) per-link sequential in-place DFPS without video-idle handshake; (c) composer fallback from missing SDE properties | (a) LIKELY, (b) LIKELY, (c) UNPROVEN | p50 commit 8.15 ms vs 8.33 ms budget (P618-023); `dpu_encoder_phys_vid.c:530-548`, `dsi_host.c:2782-2805`; SDE props absent (`msm_drv.c:798-812`) |
| Notification-bar text flicker | (a) DSC PPS pic_width 1800 vs 900 per link; (b) no insert-black/CABC/dimming/HBM; (c) DFPS tearing; (d) backlight curve | (a) LIKELY (source CONFIRMED), (b)-(d) UNPROVEN | `dsi_host.c:1048` vs `dsi_panel.c:4558-4561`; `panel-novatek-nt36532.c:840`; P618-027 no backlight change observed |
| Control Center flaky / restarts | (a) KGSL waittimestamp not retiring -> SystemUI ANR; (b) present/validate latency on transitions; (c) missing SDE event/retire ABI | (a) LIKELY mechanism, UNPROVEN trigger; (b) LIKELY; (c) POSSIBLE | ANR trace in `gsl_command_waittimestamp` (P618-028); 70 presentFence:-1 in 5 s (P618-021) |
| Wake corruption | (a) 594 ms synchronous modeset; (b) off sequence skips 0x28/0x10 then cuts rails; (c) reset waveform; (d) no post-off regulator delay | (a) CONFIRMED timing; (b) LIKELY; (c),(d) POSSIBLE | P618-024; `panel-novatek-nt36532.c:619-637,680-681` vs `dsi_panel.c:5333`, `DTBO:10818` |
| No auto-rotation / sensors | Sensor PD never up: no PDR client, pd-mapper lacks `adsp_sensor_pd`, no remote heap/ION, no SSC | Root cause CONFIRMED at interface level | P618-015/025; `fastrpc.c` no PDR; `qcom_pd_mapper.c:510-517` |
| Dolby broken | (a) WSA881x/WSA macro absent; (b) ALSA control-name mismatch; (c) SLIMbus/WCD-DSP nodes missing | (a),(b) LIKELY; (c) UNPROVEN for Dolby | `pipa.config:5560,5580,7901`; `q6dsp-lpass-ports.h:110,118`; ROM `audio_effects.xml`, `mixer_paths.xml` |
| Video playback/recording | (a) 32-bit C2 init fails before device open; (b) /dev/video32/33 vs video0/1; (c) no CVP/vidc ABI | (a) UNPROVEN cause; (b) CONFIRMED mismatch; (c) CONFIRMED | P618-026; `msm_v4l2_vidc.c:36` vs `vdec.c:1814` |
| Camera crash | No camera KMD at all | CONFIRMED | P618-015; `pipa.config:4354` |
| Lag / CPU burn | sscrpcd/adsrpcd/audiopd retry loops | CONFIRMED | ~25 % CPU (P618-015) |

## 2. Phase A - diagnostics to run before any change

### A1. KGSL ANR snapshot (highest value for jitter/CC)
- Hypothesis: a drawqueue timestamp does not retire, so SystemUI blocks 30 s.
- Tool: `/data/local/tmp/p20-snapshot-on-anr.sh` (already on device, source in
  `capture/p0-20261218/`).
- Run: enable the kgsl trace set, loop CC open/tap/close until `am_anr systemui`.
- Capture on ANR: full ftrace, `/sys/kernel/debug/kgsl/events`, per-RB timestamps,
  dispatcher sysfs, `dmesg`, the blocked RenderThread stack, and the ioctl return code.
- Pass criterion: the trace shows the stuck context id + requested timestamp + last
  retired timestamp per RB, and whether a CP fault/preemption event exists.
- If the ioctl returns -ETIMEDOUT with no CP fault: H3/H4/H5 gain weight.
- If a CP fault/hang is logged: H1/H2 gain weight.

### A2. DSC PPS runtime confirmation
- Static evidence is CONFIRMED (6.18 sends full width, 4.19 halves it). Before patching,
  capture the PPS bytes actually sent: enable dynamic debug for `dsi_host`/`dsi`
  (`echo 'file dsi_host.c +p' > /sys/kernel/debug/dynamic_debug/control`) and read the
  "Mode %dx%d" / packet-size lines at boot; or kprobe `dsi_host_transfer` and dump the
  PPS buffer.
- Pass criterion: PPS pic_width field = 1800 on 6.18 vs 900 per link on 4.19.

### A3. Panel off-sequence trace
- kprobe `dsi_cmd_tx`/`dsi_host_transfer` while turning the screen off.
- Pass criterion: confirm no 0x28/0x10 is sent on normal disable, then rails drop.

### A4. Composer property dependency
- `adb shell dumpsys SurfaceFlinger` + logcat at composer init, and a strings/disassembly
  pass over `libsdmcore.so` for `drmModeObjectGetProperty` name lookups.
- Pass criterion: a list of SDE properties the composer requests and treats as optional
  vs fatal.

### A5. Dolby path
- `logcat -b all -d | grep -iE "dolby|dms|dap|wcd|slimbus|avtimer"`,
  `dumpsys media.audio_flinger`, and compare the kernel's ALSA controls with the ROM's
  `mixer_paths.xml`/`audio_controls.txt` names.
- Pass criterion: the exact missing control or /dev node the DMS HAL fails on.

## 3. Phase B - one-change experiments (ranked, each with rollback)

### B1. Dual-DSI DSC pic_width (display, low complexity, high expected value)
- Hypothesis: PPS advertises 1800 px per link instead of 900, so the panel/DPU slice
  geometry disagrees (panel ctx 2 slices vs DPU 4), producing text scatter/flicker.
- Evidence: 4.19 `dsi_panel.c:4558-4561` halves for panel-count 2; 6.18 `dsi_host.c:1048`
  uses hdisplay. Panel declares 2 slices (`panel-novatek-nt36532.c:840`).
- Change: in `dsi_host.c` DSC setup, use `mode->hdisplay / msm_host->dual_link_count`
  (or the panel's declared slice geometry) for `pic_width`, keeping slice_width.
- Build/flash: CI build, verify artifact hash, repack boot_b, flash boot_b only.
- Test: boot, panel init status errors, surfaceflinger present errors, visual check of
  text/icons, 6-swipe burst timestats, screen off/on x5.
- Pass: no panel/DSC errors in dmesg, no new presentFence failures, text no longer
  scattered. Rollback: previous boot_b image (dumped before flash).

### B2. Panel off sequence + rail timing (display)
- Hypothesis: rails are cut without 0x28/0x10 and without post-off delay, leaving the
  panel in a bad state for the next wake.
- Change: always send 0x28, 120 ms, 0x10 on disable; broadcast to both links; add the
  10 ms post-off delays.
- Test: 10 wake/sleep cycles, panel status reads, present errors at wake, visual check.
- Pass: fewer presentFence:-1 bursts at wake; no panel errors. Rollback: boot_b.

### B3. DFPS in-place path A/B (display)
- Hypothesis: the experimental per-link timing rewrite causes tearing/jitter.
- Experiment 1: boot with `pipa_dfps=0` (module param) - if jitter disappears, the
  in-place path is implicated.
- Experiment 2 (if implicated): pair the two links and wait for video idle before the
  DSI_TOTAL write, mirroring 4.19 `dsi_ctrl.c:2501-2577`.
- Pass: no tearing in a 60/90/120/144 switch loop; commit p90 within budget.

### B4. KGSL A/B tests (GPU, one at a time)
- B4a: single ringbuffer / preemption off (module param if available, else minimal
  patch). Tests H2/H5. Pass: waittimestamp no longer stuck.
- B4b: restore CONTEXTIDR + `cp_invalidate_state` in the pagetable switch. Tests H1.
  Pass: SMMU faults/mismatches disappear and waits retire.
- B4c: re-add a software fault-detect timer. Tests H3. Pass: a wedge produces a fault
  and recovery instead of a 30 s silent wait.
- Each: build, flash boot_b, run A1's repro, compare snapshots. Keep only changes that
  pass; never stack two KGSL changes in one build.

### B5. Sensors chain (later; owner parked it)
Order by dependency:
1. `create_static` remote heap path (acf6a5df8 is flashed but unexercised) - run a
   kprobe test that actually triggers it.
2. Legacy ION `ION_IOC_FREE`/heap coverage in the shim.
3. Minimal PDR client for `msm/adsp/sensor_pd` + add `adsp_sensor_pd` to the kernel
   pd-mapper table (4.19 `adsprpc.c:5152-5187`).
4. Re-test attach pd=2 and `dumpsys sensorservice`.
- Pass: sensor list non-empty and auto-rotate works.

### B6. Audio/Dolby (audio)
1. Enable WSA881x + WSA macro (or remove WSA controls from the mixer path if the HW is
   not WSA on pipa - verify the board first).
2. Add a control-name alias layer for `WSA_CDC_DMA_*`/`RX_CDC_DMA_*`.
3. Enable SLIMbus NGD; add avtimer/wcd-dsp-glink only if A5 proves Dolby needs them.
4. Test: speaker playback, headphone, mic, Dolby demo, logcat DMS errors.
- Pass: no DMS init error and audible Dolby effect. Rollback: boot_b/vendor image.

### B7. Media (video)
1. Disassemble `libqcodec2_v4l2codec.so` (recovered .gnu_debugdata) to find the
   pre-open init failure.
2. Only after that: node-numbering strategy or a vidc-compatible shim.
- Pass: `screenrecord` H.264 configure succeeds; playback of a known file works.

## 4. Ordering and rationale

1. A1-A5 diagnostics (no risk).
2. B1, B2, B3 (display; directly target jitter/flicker/CC; each is a small, isolated
   kernel change).
3. B4 (KGSL; deeper, do after display evidence so ANRs are not confounded).
4. B6 (Dolby/audio).
5. B5/B7 (sensors, video) - larger ports, park unless the owner reprioritizes.

## 5. Acceptance criteria

- Two consecutive clean boots, `sys.boot_completed=1`, no critical service loop.
- Display: 1800x2880 at the configured rate; no reproducible icon jitter, text scatter
  or notification flicker in a defined 10-minute interaction script; no presentFence:-1
  burst at wake; no DPU/DSI error; KGSL waits retire.
- Control Center: opens, tiles toggle reliably 10/10, no SystemUI ANR/kill.
- Sensors: sensor list non-empty; auto-rotate works.
- Dolby: effect audible and no DMS init failure.
- Video: H.264 encode via screenrecord and local H.264/HEVC playback.
- No data wipe; every flash preceded by a dump/hash of the previous partition.

## 6. Executed in this pass

- Only static analysis and report writing; no kernel change, no flash, no data wipe.
- Runtime diagnostics A1-A5 are queued as the next session steps; A1 tooling already
  exists on the device.
