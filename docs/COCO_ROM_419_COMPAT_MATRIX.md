# COCO HyperOS 4 ROM - what it calls, what 4.19 answered, what 6.18 does not

Date: 2026-12-18. Read-only analysis.
Question answered: with the same COCO HyperOS userspace, which kernel interfaces worked on
4.19 and fail/miss on the 6.18 kernel?

Sources: ROM package `HyperOS4-CypherZZZ_Coco-pipa` (README, checksums read; super/super.img,
firmware/boot.img = 4.19 kernel, vendor_boot, dtbo). Extracted userspace trees
`_ref/port_vendor`, `_ref/official_vendor`, `_ref/port_odm`. 4.19 providers from the real
`pipa-t-oss` tree (`_ref/pipa-419-oss`), `_ref/stock_config.txt` (4.19.157 stock) and
`_ref/port_config.txt` (4.19.325 COCO-era), DT/DTBO dumps. 6.18 status from
`pipa-kernel-6.18` (branch `android17-6.18-lts`, `ci-out/pipa.config`) and runtime evidence
from `BOOT_LOG.md` P618-015..P618-030.

Confidence: CONFIRMED = interface exists/does not exist in source; LIKELY = consumer exists
and provider is missing/mismatched; UNPROVEN = consumer dependency not proven without
disassembly of the vendor binary.

---

## 1. Graphics / display

| Interface the ROM calls | Consumer | 4.19 provider | 6.18 status |
|---|---|---|---|
| `/dev/kgsl-3d0` + `/sys/class/kgsl/kgsl-3d0/*` | libgsl, gralloc, memtrack, perf HAL | QCOM_KGSL + KGSL_IOMMU | PRESENT, same UAPI; behavior differs (see 419_VS_618_KERNEL_COMPARISON.md section 1) |
| `/dev/dri/card0` SDE properties/ioctls (RETIRE_FENCE, ROI, LP, qsync, frame-trigger, MSM_REGISTER_EVENT, SDE_WB_CONFIG, POWER_CTRL) | QTI composer, libsdm, gralloc@4.0 | techpack SDE (`sde_connector.c:3079-3197`, `sde_crtc.c:5298-5446`, `msm_drv.c:1648-1661`) | ABSENT on mainline DPU (`msm_drv.c:798-812`); only standard DRM props |
| `/sys/class/drm/card0-DSI-1/{disp_param,dynamic_fps,doze_brightness,panel_info,mipi_reg,oled_pmic_id,wp_info,disp_pcc,disp_count}` | init.target.rc:134-153, display color HAL | SDE DSI sysfs | ABSENT |
| `dynamic_dsi_clock`, DSI dbg bus | composer / debug | SDE DSI | ABSENT |
| `/sys/class/backlight/panel0-backlight/*` incl. `brightness_clone`; `panel1-backlight` | light HAL, composer | dual KTZ8866 + WLED | PARTIAL: KTZ8866 registers `panel0-backlight` only; no `brightness_clone`, no panel1 |
| Panel command ABI: HBM, CABC, dimming, insert-black, per-rate pen commands, doze/LP, ESD | composer, light HAL | `dsi_panel.c:923-980`, `dsi_panel_mi.c:371-400` | ABSENT in `panel-novatek-nt36532.c` |
| Seamless DFPS (porch-only switch, 120/144/90/60/50/48/30) | composer | `dsi_display.c:4066-4792`, `dsi_ctrl.c:2501-2577` | PARTIAL: 4 fixed modes; experimental in-place rewrite; no seamless advertisement |

Symptom link: CONFIRMED ABI gaps; composer dependency per property UNPROVEN. The
composer's present/validate stalls and the 594 ms wake commit are measured
(P618-021/023/024). DSC PPS width mismatch (4.19 halves for dual-DSI, 6.18 does not)
is CONFIRMED in source and LIKELY for text/flicker artifacts.

## 2. Sensors / ADSP

| Interface | Consumer | 4.19 provider | 6.18 status |
|---|---|---|---|
| `/dev/adsprpc-smd`, `-secure` | sscrpcd, adsrpcd, sensor HAL, libsdsprpc | MSM_ADSPRPC | PARTIAL compat (`fastrpc.c:2701-2735`); GETPERF unhandled; ION_IOC_FREE unsupported |
| Sensor PD (`msm/adsp/sensor_pd`) via PDR/service-locator | vendor libadsprpc | `adsprpc.c:63-73,5152-5187` + pd-mapper | ABSENT: no PDR client in fastrpc; kernel pd-mapper SM8250 table lacks `adsp_sensor_pd` (`qcom_pd_mapper.c:510-517`) |
| `/dev/sensors` SSC (`SENSORS_SSC`) | `sensors.ssc.so`, sensors@1.0-service | `stock_config.txt:5730` | ABSENT (no SSC driver enabled) |
| ADSP/SLPI/CDSP boot sysfs `/sys/kernel/boot_*` | init.qcom.rc:75-78, init.vendor.sensors.rc:34 | MSM_PIL, CDSP loader | ABSENT; `pipa-ssr-compat.c` exposes `/dev/subsys_*` only |
| ION heaps ADSP(22), SECURE(9), CAMERA(20), CONTIG(26), secure-display(13/10/14) | libadsprpc, camera, gralloc | ION + msm_ion | PARTIAL: legacy_ion shim serves only qsecom/system; other heaps `-EINVAL` |

Runtime: attach `pd=2` EPERM, `pd=0` `0x8000041a`; "No Sensors on the device";
sscrpcd/adsrpcd/audiopd retry loops ~25-38 % CPU. Auto-rotation dead, lag aggravated.

## 3. Media / video

| Interface | Consumer | 4.19 provider | 6.18 status |
|---|---|---|---|
| `/dev/video32` (dec), `/dev/video33` (enc) | 32-bit libqcodec2_v4l2codec | msm_v4l2_vidc | MISMATCH: venus exposes /dev/video0/1 |
| `/dev/msm_vidc_*`, `/dev/cvp*`, `/sys/.../cvp/boot` | OMX HAL, libcvp2, init.qcom.rc:78 | MSM_VIDC, MSM_CVP_V4L2 | ABSENT (only Venus; no CVP driver) |
| `/dev/ion` legacy heaps for video/secure | codec2, gralloc | ION | PARTIAL shim |

Runtime: C2 encoder created but "Interface is not initialized"; it never opens a V4L2 node;
playback not tested (no media). Hardware video is CONFIRMED broken.

## 4. Camera

| Interface | Consumer | 4.19 provider | 6.18 status |
|---|---|---|---|
| `/dev/media%d`, `/dev/video*`, `/dev/v4l-subdev*`, `/dev/gemini0`, `/dev/jpeg*` | camera.qcom.so, CamX provider | Spectra camera_v2 media controller | ABSENT: CAMSS disabled (`pipa.config:4354`), no downstream Spectra driver |

Runtime: provider SIGABRT in `CamX::HwEnvironment::Initialize`, 0 camera devices.
CONFIRMED: cannot work without a camera KMD.

## 5. Audio / Dolby

| Interface | Consumer | 4.19 provider | 6.18 status |
|---|---|---|---|
| `SLIMBUS_7_RX/TX` ports, SLIMbus NGD controller | audio HAL, BT SCO, codecs | SLIMBUS + SLIMBUS_MSM_NGD | ABSENT: `SLIM_QCOM_NGD_CTRL` unset (`pipa.config:7901`); ports stop at SLIMBUS_6_TX |
| `WSA_CDC_DMA_RX_0`, `RX_CDC_DMA_RX_0` mixer controls | audio HAL, Dolby tuning | WSA881x + bolero | NAME MISMATCH: kernel uses `WSA_CODEC_DMA_*`/`RX_CODEC_DMA_*`; WSA macro and WSA881x disabled (`:5580,5560`) |
| `/dev/wcd-dsp-glink`, `/dev/wcd_dsp0_control`, `/sys/kernel/wcd_cpe0/fw_name` | sound trigger, WCD-DSP paths | CLO WCD DSP/CPE | ABSENT |
| `/dev/audio_slimslave`, `/dev/avtimer`, `/dev/spidev2.0` | audio HAL / timing | CLO audio-kernel | ABSENT |
| ADSP audio effects (DAP/Dolby), ASM/ADM/AFE/APR | vendor.dolby.hardware.dms@2.0, libhwdap | MSM_ADSPRPC + q6 audio | PARTIAL: q6 APM/ASM/AFE/ADM/routing + APR/GPR present; exact control names only partly matched (CONTRACT.md:108) |

Dolby: DMS HAL + libhwdap/libswdap/libswvqe are present in the ROM and wired through
`audio_effects.xml`. CONFIRMED: several kernel-side dependencies (SLIMbus, WCD-DSP,
WSA controls) are missing or renamed. Whether Dolby itself opens those nodes is
UNPROVEN without binary disassembly.

## 6. Other vendor interfaces (context, not current priority)

| Interface | 4.19 provider | 6.18 status |
|---|---|---|
| `/sys/class/usbpd/usbpd0/*`, `pd_authentication`, `bms*/authentic` | SMB5, PD policy, DS28E16, FG gen4 | ABSENT (TCPM + simple charger only) |
| `/sys/class/thermal/thermal_message/*`, battery cooling | Xiaomi thermal + QTI cooling | PARTIAL (4 attrs, needs a battery zone not in pipa DTS) |
| `/dev/stune/*`, `sched_boost`, `/dev/migt`, metis | SCHED_TUNE, MSM_PERFORMANCE | ABSENT (UCLAMP only) |
| `/dev/xiaomi-touch`, touch sysfs (fod, selftest, palm) | NT36532 hostdl + touchfeature | PARTIAL (`nt36xxx_xiaomi.c:184-214`) |
| `/dev/nanodev0`, `/sys/class/drv8846/*` | Nano keyboard + camera motor | ABSENT |
| fingerprint nodes (`goodix`, `fortsense`, `fpc`) | vendor fingerprint drivers | ABSENT |
| NPU `/sys/devices/virtual/npu/msm_npu/boot` | MSM_NPU | ABSENT |
| `/dev/qseecom`, `/dev/smcinvoke` | keymaster, gatekeeper | PRESENT |
| QRTR/SMD/GLINK, IPA, rmnet | modem stack | QRTR/GLINK PRESENT; IPA ABSENT |

## 7. Ranked failing expectations (impact order)

1. ADSP sensor chain (PDR + heap + ION) - sensors/auto-rotation dead, CPU burn/lag.
   CONFIRMED missing pieces.
2. Display SDE ABI + commit/DFPS/panel behavior - jitter, text flicker, Control Center
   flakiness, wake corruption. ABIs CONFIRMED missing; per-symptom causality
   LIKELY/UNPROVEN.
3. KGSL behavior on the vendor Adreno blob - SystemUI ANR, app restarts, jitter.
   Divergences CONFIRMED, exact stuck mechanism UNPROVEN.
4. Audio/Dolby kernel dependencies (WSA, SLIMbus, WCD-DSP, control names) - Dolby and
   speaker paths. Gaps CONFIRMED, Dolby dependency LIKELY/UNPROVEN.
5. Media/video node + vidc/CVP ABI - hardware video playback/recording broken.
   CONFIRMED structural mismatch.
6. Camera KMD - camera cannot work. CONFIRMED.
7. Legacy ION heaps - affects adsprpc, gralloc, camera, secure display. CONFIRMED.
8. Charger/PD/battery auth, thermal mailbox, sched/perf boosts, NPU, fingerprint,
   nano keyboard - non-blocking feature gaps. CONFIRMED.

## 8. What is NOT a ROM issue

- The ROM does not need a rebuild: it ships the same vendor userspace that ran on 4.19.
  The missing pieces are kernel drivers/ABIs on the 6.18 side.
- Control Center touchability and blur: userspace composition behavior, not a kernel
  interface (BOOT_LOG P618-027/028).
- Wi-Fi framework/netd failures: userspace service bugs; wlan0 works.
- Console text over UI: inherited `console=tty0`.
- Battery percent: SELinux labeling + health HAL, kernel reports presence.

## 9. Evidence gaps

- Binary dependency tables (libsdm, libadsprpc, libqcodec2, Dolby DMS, sscrpcd):
  strings only, no disassembly in this pass.
- COCO 4.19.325 config source (`_ref/port_config.txt` used) vs the ROM's actual boot.img
  config - assumed matching; not re-extracted here.
- Vendor super.img was not re-extracted; `_ref/port_vendor` is the working v6/v4 vendor
  tree. Checksum verification of the ROM package was not redone (read-only pass).
- SSC and kona audio-kernel sources are not in the OSS branch.
