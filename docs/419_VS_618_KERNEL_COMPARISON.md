# 4.19 vs 6.18 kernel comparison - Xiaomi Pad 6 (pipa, SM8250)

Date: 2026-12-18. Read-only source comparison, no device changes.
Owner statement being investigated: the COCO HyperOS 4 userspace works perfectly on the
4.19 kernel and breaks on 6.18 (graphics, Control Center, Dolby, sensors).

## Method and sources

- 4.19 reference: Xiaomi MiCode `Xiaomi_Kernel_OpenSource`, branch `pipa-t-oss`
  (Android 13, Linux 4.19), extracted to `_ref/pipa-419-oss`
  (KGSL `drivers/gpu/msm`, SDE `techpack/display/msm`, video `techpack/video`,
  camera+vidc `drivers/media/platform/msm`, `drivers/char/adsprpc.c`,
  `drivers/soc/qcom`, `sound/soc`).
- 6.18 target: `arpittailang/pipa-kernel-6.18`, branch `android17-6.18-lts`
  (`drivers/gpu/msm`, `drivers/gpu/drm/msm`, `drivers/misc/fastrpc.c`,
  `drivers/media/platform/qcom/venus`, `sound/soc/qcom`).
- ROM userspace: COCO HyperOS package `HyperOS4-CypherZZZ_Coco-pipa`; extracted
  vendor tree `_ref/port_vendor`; 4.19 config `_ref/stock_config.txt`,
  `_ref/port_config.txt`; DT/DTBO dumps `_ref/official_vendor_boot_dtb.txt`,
  `_ref/official_pipa_dtbo.txt`.
- Runtime evidence: `pipa-kernel-6.18/docs/BOOT_LOG.md` entries P618-015..P618-030.

CORRECTION to earlier sessions: `_ref/ksrc_exact` and `_ref/kernel_5cfb321e.tar.gz`
are ACK 6.12/6.18 lineage, not 4.19. Conclusions drawn by comparing the 6.18 tree with
those copies (e.g. "wait path is byte-identical") compare 6.18 with itself and are void.
Everything below uses the real `pipa-t-oss` tree.

Confidence labels: CONFIRMED = read directly in source; LIKELY = strong static evidence;
UNPROVEN = plausible, needs a runtime trace.

---

## 1. GPU / KGSL

### 1.1 What exists in 6.18 that 4.19 never had

- hwsched backend and `dispatch_ops` indirection (`adreno_dispatch.c:2704-2757`).
  A650 still uses the software scheduler, so hwsched itself is not the jitter cause.
- Per-device FIFO scheduler kthread and lockless per-RB job queues
  (`adreno_dispatch.c:729-832,2331-2383`).
- Event callbacks on a FIFO kthread worker instead of a workqueue
  (`kgsl_events.c:26`, `kgsl.c:5225-5233`).
- Reworked preemption (`CP_CONTEXT_SWITCH_CNTL`, completion in the scheduler worker,
  `CP_SET_AMBLE` with `FIELD_PREP` lengths) (`adreno_a6xx_preempt.c:94-475`).
- Port-specific pagetable switch: `CP_SMMU_TABLE_UPDATE`/`CP_MEM_WRITE` carry the KGSL
  context id instead of CONTEXTIDR, scratch contextidr forced to 0, no
  `cp_invalidate_state` (`adreno_a6xx_ringbuffer.c:37-70`, `adreno.h:1737-1750`).
- `CP_SET_MARKER` IFPC disable/enable around every submission
  (`adreno_a6xx_ringbuffer.c:305-306,389-390`).
- `kgsl_timeline` user dma-fence timelines (`kgsl_timeline.c`), hw fences via
  SYNX/msm_hw_fence (disabled in pipa defconfig:4668), per-context hw fence lists.
- Non-contiguous memstore mapped through a token address
  (`adreno.c:1320,2295-2310`, `kgsl_iommu.h:29`, `kgsl.c:4570-4596`).
- Eventlog (`kgsl_eventlog.c`), GMU fault types (`adreno.h:299-307`),
  `fault_recovery_mutex` + suspend recovery gate (`adreno_dispatch.c:1908-1936`).
- The software fault-detect timer was REMOVED (`adreno_dispatch.h:98` is only a
  vestigial prototype).

### 1.2 What 4.19 does differently for A650

- No hwsched at all. A650 runs the single software dispatcher (`adreno_dispatch.c`).
- A650v2 has `ADRENO_PREEMPTION` (`adreno-gpulist.h:1249-1254`), so 4 ringbuffers
  (`adreno_ringbuffer.c:379-382`).
- Pagetable switch is a separate internal RB submission:
  `CP_SMMU_TABLE_UPDATE(ttbr0, CONTEXTIDR, cb_num)` + `CP_MEM_WRITE(ttbr0, contextidr)`
  + `cp_invalidate_state` (`adreno_iommu.c:254-349`, `adreno_drawctxt.c:593-645`).
- The previous drawctxt reference is held until the switch timestamp retires through
  an RB event (`adreno_drawctxt.c:635-644`).
- Preemption IRQ callback updates cur/next RB and clears the state directly
  (`adreno_a6xx_preempt.c:427-484`); KMD postamble is `CP_REG_RMW` on
  PERFCTR_SRAM_INIT_CMD + `CP_WAIT_REG_MEM` on PERFCTR_SRAM_INIT_STATUS
  (`adreno_a6xx_preempt.c:556-569,796-815`).
- A 200 ms software fault-detect timer compares per-RB retired timestamp and fault
  registers, and raises `ADRENO_TIMEOUT_FAULT` when there is no progress
  (`adreno_dispatch.c:150-169,208-250,2602-2628`).
- Memstore is contiguous and mmap'd at its real GPU address (`adreno.c:1559-1566`,
  `kgsl.c:4526-4554`).

### 1.3 The wait-timestamp path (SystemUI ANR)

Both trees share the same ioctl entry and the same context-event logic:
`kgsl_ioctl_device_waittimestamp_ctxtid` (4.19 `kgsl.c:1801-1831` / 6.18 `kgsl.c:2017-2047`)
-> `adreno_waittimestamp` (4.19 `adreno.c:3641-3676` / 6.18 `adreno.c:2937-2972`)
-> `adreno_drawctxt_wait` (4.19 `adreno_drawctxt.c:138-192` / 6.18 `:139-193`)
-> `wait_event_interruptible_timeout` on the context event group.
Retirement happens only when the dispatcher processes the event group and reads the
context memstore eoptimestamp (4.19 `adreno_dispatch.c:2541` / 6.18 `:2357`).
The vendor driver uses a 30000 ms timeout, so a non-retiring timestamp always becomes
a 5 s input ANR.

Ranked hypotheses for "timestamp never retires" (from the source diff):

| # | Hypothesis | Confidence | Evidence |
|---|---|---|---|
| H1 | Pagetable/context-switch programming diverges from the vendor-proven sequence (CONTEXTIDR vs KGSL id, no cp_invalidate_state) | LIKELY (divergence CONFIRMED, causality UNPROVEN) | 4.19 `adreno_iommu.c:273-344`, `adreno_drawctxt.c:593-645`; 6.18 `adreno_a6xx_ringbuffer.c:37-70`, `adreno.h:1747` |
| H2 | Preemption postamble can wedge the CP (unguarded CP_WAIT_REG_MEM in 4.19 vs guarded in 6.18) | LIKELY (divergence CONFIRMED, causality UNPROVEN) | 4.19 `adreno_a6xx_preempt.c:556-569,796-815`; 6.18 `adreno_a6xx_preempt.c:494-551,736-752`, guard `adreno_a6xx_ringbuffer.c:88-113` |
| H3 | Removal of software fault detection turns a wedge into a silent 30 s wait | LIKELY (removal CONFIRMED) | 4.19 `adreno_dispatch.c:150-169,2602-2628`; 6.18 only `adreno_dispatch.h:98` |
| H4 | Lost wakeup on the events kthread | POSSIBLE | 4.19 `kgsl_events.c:24`; 6.18 `kgsl_events.c:26`, `kgsl.c:5225-5233` |
| H5 | Preemption completion in worker leaves cur_rb unchanged | POSSIBLE | 4.19 `adreno_a6xx_preempt.c:470-481`; 6.18 `:419-475` |
| H6 | Recovery leaves context valid and un-retired | POSSIBLE | 4.19 `adreno_dispatch.c:2100,2247-2258`; 6.18 `adreno_dispatch.c:1912-1936,2053-2064` |

Ruled out as differentiators: ioctl/UAPI/compat translation and timestamp math
(4.19 `kgsl.c:1801-1831` vs 6.18 `kgsl.c:2017-2047`; 4.19 `adreno_ringbuffer.c:1249-1288`
vs 6.18 `:387-426`).

Evidence needed: the ioctl return code, `/sys/kernel/debug/kgsl/events`, per-RB retired
timestamps, dispatcher/preemption state and a CP snapshot at ANR time (see fix plan).

---

## 2. Display (SDE vendor stack vs mainline DPU)

### 2.1 Stack

| Component | 4.19 (`techpack/display/msm`) | 6.18 (`drivers/gpu/drm/msm`) |
|---|---|---|
| Commit entry | custom `msm_atomic.c:663-786`, per-CRTC pending wait `:731-741` | `msm_kms.c:27` `drm_atomic_helper_commit` |
| Commit tail | `msm_atomic.c:502-542` on per-CRTC SCHED_FIFO threads (`msm_drv.c:558-604`) | `msm_atomic.c:213-335`, submitter/workqueue |
| Kickoff | `sde_kms.c:1023-1053` from `msm_atomic.c:433-436` | `msm_atomic.c:313` -> `dpu_kms.c:594-606` |
| Frame-flush wait | VSYNC IRQ: `msm_atomic.c:533` -> `sde_kms.c:1221-1282` -> `sde_encoder.c:6011-6060` -> `sde_encoder_phys_vid.c:869-912` | CTL flush register poll, 50 ms: `msm_atomic.c:233,319` -> `dpu_kms.c:621-669` -> `dpu_encoder_phys_vid.c:530-548` |
| Flip completion | after vsync; retire fence `sde_connector.c:1952-1963` | at complete_commit `dpu_crtc.c:752-757`; no retire-fence property |
| Async cursor commit | none (serialized) | `msm_atomic.c:62-102,139-166` |

CONFIRMED: both wait synchronously for the frame flush, but 4.19 waits for the real
VSYNC IRQ on a dedicated RT thread, while 6.18 polls the CTL flush register on the
submitter context and also runs an async cursor commit path.

### 2.2 Panel driver (nt36532/M82)

- Reset: stock 0/10, 1/3, 0/3, 1/15 ms (`DTBO:10756`) vs 6.18 12 ms steps on normal
  wake (`panel-novatek-nt36532.c:104-114`); the fast-resume path matches stock
  (`:504-517`).
- Rails: stock 2 ms post-on / 10 ms post-off per rail (`DTBO:11364-11415`) vs 6.18 bulk
  enable + 120 ms (`:497`) and bulk disable with no post-off delay (`:681`).
- Off sequence: stock always sends 0x28 (32 ms), then 0x28, 120 ms, 0x10
  (`DTBO:10818-10819`, `dsi_panel.c:5333`). 6.18 SKIPS off commands on normal disable
  and just cuts rails (`:619-637,680-681`).
- Broadcast: stock sends panel commands to both DSI links (`dsi_display.c:2912-2930`);
  6.18 sends init/off to link 0 only (`:162,567`).
- DSC PPS: CONFIRMED difference - 4.19 halves `pic_width` when panel-count=2
  (`dsi_panel.c:4558-4561`), 6.18 writes the full `mode->hdisplay` (`dsi_host.c:1048`).
  The panel context declares 2 slices (`panel-novatek-nt36532.c:840`) while the DPU
  computes 4 from the full width (`dpu_encoder.c:2129`).
- ESD: stock IRQ-based with two ESD GPIOs (`dsi_panel_mi.c:371-400`); 6.18 reads status
  once per prepare/enable (`:388,551`).
- HBM/CABC/dimming/insert-black: full set in stock (`dsi_panel.c:923-980`,
  `DTBO:10851-10880`); none in 6.18.
- Refresh list: stock 120/144/90/60/50/48/30 (`DTBO:10778`) vs 6.18 120/60/90/144.

### 2.3 Dynamic FPS

- 4.19 does seamless porch switching: `dsi_display.c:6975-6993` only permits porch
  deltas, arms the timing DB with a HW-recommended 2 ms delay
  (`dsi_ctrl.c:2501-2577`), phase-locks kickoff to the active region and optionally
  waits a vblank (`sde_encoder.c:5115-5143,5980-6009`), releases the DB post-kickoff
  (`dsi_drm.c:1151-1170`).
- 6.18 exposes four complete modes and explicitly does not advertise seamless
  switching (`panel-novatek-nt36532.c:687-739`). Its experimental in-place path
  (`pipa_dfps`, default on) rewrites `DSI_TOTAL` and raw timing-DB registers under
  cmd_mutex without waiting for video-engine idle (`dsi_host.c:2782-2805`,
  `dpu_kms.c:147`), arms the two links sequentially (`dsi_manager.c:216,329-340`),
  and falls back to a full panel power cycle when the switch is rejected
  (`retain_refresh_state` default off, `:58-60`).

### 2.4 Composer-facing ABI gaps (ranked)

1. MSM ioctls `MSM_REGISTER_EVENT`, `MSM_DEREGISTER_EVENT`, `MSM_RMFB2`,
   `MSM_POWER_CTRL`, `SDE_WB_CONFIG` (4.19 `msm_drv.c:1648-1661`) are absent in 6.18
   `msm_drv.c:798-812`.
2. `RETIRE_FENCE` connector property and `output_fence` CRTC property
   (`sde_connector.c:3145-3146`, `sde_crtc.c:5306-5311`) absent; only OUT_FENCE_PTR.
3. `sde_drm_roi_v1` ROI on connector/CRTC (`sde_connector.c:3112-3114`,
   `sde_crtc.c:5369-5370`) absent.
4. LP doze enum and `dim_layer_v1` (`sde_connector.c:3194-3197`,
   `sde_crtc.c:5379-5384`) absent.
5. `qsync_mode`, `frame_trigger_mode`, `autorefresh`, `topology_name/control`
   (`sde_connector.c:3153-3193`) absent.
6. HDR props/metadata, PP dither, `bl_scale`, `sv_bl_scale`
   (`sde_connector.c:3099-3173`) absent.
7. Plane properties (`input_fence`, `excl_rect_v1`, `color_fill`, `mi_layer_info`,
   SSPP capability blobs) (`sde_plane.c:3588-3634`) vs standard DPU properties only
   (`dpu_plane.c:1744-1762`).

`libsdmcore.so` strings contain "qsync", "msm_drm", "RETIRE fence",
"CONNECTOR_SET_FRAME_TRIGGER", "vendor.display.disable_dynamic_fps",
"vendor.display.defer_fps_frame_count" - so at least some of these are referenced by
the composer. Which ones are required is UNPROVEN without disassembly.

### 2.5 Symptom mapping (display)

| Symptom | Ranked causes | Confidence |
|---|---|---|
| Icon jitter / scattered icons | 120 Hz budget edge (measured p50 8.15 ms vs 8.33 ms) + CTL-flush completion instead of vsync; per-link sequential DFPS rewrite without video-idle handshake; missing SDE properties forcing composer fallback | LIKELY |
| Notification-bar text flicker | DSC PPS pic_width 1800 vs 900 and DPU 4 slices vs panel 2; no insert-black/CABC/dimming/HBM; DFPS tearing; KTZ curve vs WLED | LIKELY (PPS), UNPROVEN (others) |
| Control Center flaky | present/validate latency bursts (`presentFence:-1`), no ESD/event ABI, touch scan-sync only at enable/DFPS batch, GPU blur artifact | LIKELY (latency), UNPROVEN (others) |
| Wake corruption | 594 ms synchronous modeset; off sequence skips 0x28/0x10 then cuts rails; reset waveform differs; no post-off regulator delay | LIKELY / CONFIRMED (timing) |

---

## 3. Media / video (CVP / VIDC vs Venus)

| Requirement | 4.19 provider | ROM consumer | 6.18 status |
|---|---|---|---|
| /dev/video32 decoder, /dev/video33 encoder | `drivers/media/platform/msm/msm_v4l2_vidc.c:36,503,546-571` | 32-bit `libqcodec2_v4l2codec.so` (hardcoded paths) | mainline venus at /dev/video0 (dec) and /dev/video1 (enc) (`vdec.c:1814`, `venc.c:1604`) |
| Downstream vidc ABI (HFI, private controls) | vidc HFI driver | vendor C2/OMX HAL | mainline V4L2 M2M only |
| /dev/cvp + /sys/.../cvp/boot | `CONFIG_MSM_CVP_V4L2=y` (`stock_config.txt:3446`), `msm_v4l2_cvp.c:29-333` | `libcvp2.so`, init.qcom.rc:78 | no CVP driver in 6.18 |
| CDSP for CVP HFI | `MSM_CDSP_LOADER=y` | libcvp2 | CDSP offline, firmware absent |

Earliest failing requirement: the 32-bit C2 plugin fails during init BEFORE opening
any V4L2 node (kprobe `v4l2_open` never hits, P618-026). Behind that sits the
downstream vidc ABI, which mainline venus does not implement.

## 4. Camera

- 4.19: full Spectra camera_v2 media-controller stack (`camera_v2/msm.c:1358-1373`),
  sensor/CCI/CSIPHY/CSID/ISP/JPEG/FD subdevices, CamX provider ABI.
- 6.18: mainline CAMSS source exists and supports SM8250 but `CONFIG_VIDEO_QCOM_CAMSS`
  is not set (`pipa.config:4354`); no downstream Spectra driver; the external 6.12
  `camera.ko` cannot load on 6.18.
- Result: vendor provider SIGABRT in `CamX::HwEnvironment::Initialize`, 0 camera
  devices. CONFIRMED: vendor camera cannot work on the current 6.18 configuration.

## 5. Sensors / ADSP

- 4.19: `MSM_ADSPRPC=y` (`stock_config.txt:2565`) with PDR/service-locator clients for
  `msm/adsp/sensor_pd` and `msm/adsp/audio_pd` (`adsprpc.c:63-73,319-329,5152-5187`),
  ION ADSP heap + hyp-assign for the remote heap (`adsprpc.c:5100-5143,2724-2749`),
  SSC sensor driver (`CONFIG_SENSORS_SSC=y`, `stock_config.txt:5730`) and SLIMbus NGD.
- 6.18: mainline fastrpc compat nodes exist (`fastrpc.c:2701-2735`), but there is no
  PDR client, no DT remote heap (self-allocated DMA buffer, change acf6a5df8 untested),
  the kernel pd-mapper SM8250 table has no `adsp_sensor_pd` (`qcom_pd_mapper.c:510-517`),
  and no SSC driver is enabled.
- Runtime: attach `pd=2` returns EPERM, `pd=0` returns `0x8000041a`
  (BOOT_LOG P618-016/P618-025), sensorservice reports no sensors, sscrpcd retries
  every second burning CPU.
- Missing pieces, first blocker first: (1) create_static remote heap/ION mapping,
  (2) PDR/service-locator for the sensor PD, (3) legacy ION ioctl coverage
  (`ION_IOC_FREE 0xc0044901` unsupported), (4) SSC driver if the firmware path
  needs it.

## 6. Audio / Dolby

- Vendor userspace expects: `SLIMBUS_7_RX/TX`, `WSA_CDC_DMA_RX_0`,
  `RX_CDC_DMA_RX_0`, `/dev/wcd-dsp-glink`, `/dev/wcd_dsp0_control`,
  `/dev/audio_slimslave`, `/dev/avtimer`, `/dev/spidev2.0`, `/sys/kernel/wcd_cpe0/*`,
  and a 508-name ALSA control contract (`CONTRACT.md:108`).
- 6.18 provides: pipa sound card, WCD938x over SoundWire, LPASS RX/TX/VA macros,
  4x AW88261, q6 APM/ASM/AFE/ADM routing, APR/GPR. It does NOT provide: WSA881x and
  WSA macro (`pipa.config:5560,5580`), SLIMbus NGD controller (`:7901`), wcd-dsp-glink,
  wcd_dsp0_control, wcd_cpe, audio_slimslave, avtimer, wcd-spi.
- Confirmed mismatches: vendor control names `WSA_CDC_DMA_*`/`RX_CDC_DMA_*` vs kernel
  `WSA_CODEC_DMA_*`/`RX_CODEC_DMA_*` (`q6dsp-lpass-ports.h:110,118`).
- Dolby: the ROM ships the DMS 2.0 HAL plus `libhwdap`/`libswdap`/`libswvqe`, wired
  through `audio_effects.xml`. DAP on kona is an ADSP effect driven through
  APR/ADM/ASM/AFE - the kernel pieces exist in 6.18 in rearchitected APM/GPR form,
  but the HAL also depends on the missing SLIMbus/WCD-DSP nodes and the exact control
  names. Whether Dolby opens `/dev/wcd-dsp-glink` or only ADSP is UNPROVEN (binary
  disassembly needed). LIKELY: speaker/WSA and control-name gaps break the Dolby path
  before the DSP effect is reached.

## 7. Cross-cutting: what is new in 6.18 and not in 4.19

- Mainline-driver-based subsystems (DPU/DSI/panel, venus, fastrpc, SoundWire audio,
  CAMSS) replacing vendor techpack/CLO drivers (SDE, CVP/VIDC, adsprpc, SLIMbus/kona
  audio, Spectra).
- Kernel-side removal of vendor-only ABIs: SDE properties/ioctls, vidc HFI,
  adsprpc PDR/ION, WCD-DSP, SSC, charger/PD classes, schedtune/migt.
- New Android/GKI infrastructure: dma-buf heaps, dma-fence timelines, rpmsg/glink,
  qcom_pd_mapper, remoteproc/PAS, pstore/ramoops.
- GPU driver gained hwsched/HFI/GMU abstraction, timelines, eventlog, new
  preemption and pagetable programming, and lost software fault detection.

The pattern is consistent: 6.18 is not a "newer 4.19"; it is a different driver
architecture that reuses the same hardware and the same vendor userspace. Every
reported break maps to a vendor ABI or vendor driver behavior that 4.19 provided and
6.18 implements differently or not at all.

## 8. Evidence gaps / next measurements

- KGSL at ANR: ioctl return code, events debugfs, per-RB retired timestamps,
  preemption state, CP snapshot (fix plan step D2).
- Actual PPS bytes sent by 6.18 vs 4.19 (DSC width) - static evidence is CONFIRMED,
  register capture is pending.
- Composer property dependency table (disassembly of libsdmcore.so).
- Which of the missing ALSA controls/node paths Dolby DMS opens.
- 4.19 SSC/sensor and kona audio-kernel sources are not in the OSS branch; their
  internals remain UNPROVEN (inference from config, DTB and vendor binaries).
