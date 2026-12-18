# COCO ROM v6 fix plan (with the pipa 6.18 kernel)

Status: DRAFT for owner approval. Nothing in this document has been applied to the ROM yet.
Kernel-side fixes are already merged and verified (see docs/BOOT_LOG.md P618-039/040).

Device: Xiaomi Pad 6 (pipa, SM8250), slot B, COCO ROM (HyperOS-based),
running 6.18.68-android16-6-g3a452cfdd7ca-Elaina-4k with KernelSU root.

## Already fixed on the current build (kernel side)

| Issue | Fix | Evidence |
| --- | --- | --- |
| Control Center / status bar hang, display flicker, scattered text | kgsl: clamp cmdlist user size to struct size (4.19 compat) | P618-038/040; multi-IB submits 0 failures after the fix; owner confirmed |

## Open issues to fix in v6 (ROM side)

### 1. SystemUI restart loop - dynamic island cannot load MiPalette

- Symptom: clock appears/disappears every ~2 s, tablet cannot be unlocked. Triggered by
  alarm, USB/charging, i.e. any dynamic island data.
- Evidence: ``java.lang.Error: MiPalette unavailable on debug/root build`` at
  ``miui.systemui.dynamicisland.module.utils.MiPaletteUtils.ensureAvailable`` caused by
  ``ClassNotFoundException: miuix.mipalette.MiPalette``; classpath
  ``[MIUISystemUIPlugin.apk, /system/lib64, /system_ext/lib64]``.
  ``MiPalette`` is packaged in ``/system_ext/priv-app/MiuiSystemUI/MiuiSystemUI.apk``,
  not in ``MIUISystemUIPlugin.apk``. ``persist.sys.feature.island`` is reset to 1 at
  SystemUI start (cannot be disabled by setprop).
- Fix options (pick one in v6):
  1. Align versions: use the ``MIUISystemUIPlugin.apk`` that matches the installed
     ``MiuiSystemUI.apk`` (preferred; the plugin should come from the same ROM build).
  2. Add the MiPalette dex to the plugin classpath: patch ``MIUISystemUIPlugin.apk``
     (bundle the class) or place a dex containing it in ``/system_ext/lib64``.
  3. Disable the island feature at the plugin level if a supported switch exists.
- Constraint found: ``/system_ext`` (and ``/product``) are erofs, mounted read-only
  (``/dev/block/dm-3 on /system_ext type erofs (ro,...)``), so option 2 cannot be applied by
  remounting. It needs a KernelSU overlay module (``/data/adb/ksu/bin/ksud`` exists) or a ROM
  rebuild.
- MiPalette dex location: ``MiuiSystemUI.apk`` classes2.dex (1 entry) and classes3.dex
  (5 entries); classes.dex has none.
- Shim experiment design (NOT started, needs approval): extract classes2.dex+classes3.dex into
  a jar, install it with a KernelSU module at ``system_ext/lib64/mipalette-shim.jar``, reboot,
  then trigger an alarm and USB. Risk: duplicate classes for the plugin loader; rollback by
  removing the module directory and rebooting (adb stays available even if SystemUI loops).
- Acceptance test: trigger an alarm and plug USB; SystemUI PID stays stable, island renders.

### 2. Bluetooth cannot be turned on

- Evidence: ``/vendor/etc/vintf/manifest.xml`` declares HIDL
  ``android.hardware.bluetooth@1.0::IBluetoothHci/default``; the Android 16/17 framework
  requests AIDL ``android.hardware.bluetooth.IBluetoothHci/default`` and servicemanager
  reports "Could not find ... No alternative instances declared in VINTF".
  ``vendor.bluetooth-1-0-qti`` is SIGKILLed in a loop; BluetoothSystemServer crashes on
  every enable (state OFF).
- Secondary SELinux denials for the bluetooth domain:
  ``vendor.qti.hardware.perf2.IPerf`` (service_manager find), ``vendor_default_prop``,
  ``mcd_data_file`` (dir search), ``vendor_turbosched_prop``.
- Fix options for v6:
  1. Provide the AIDL BT HAL (``android.hardware.bluetooth.IBluetoothHci``) or a shim
     that fronts the HIDL ``bluetooth@1.0`` vendor implementation.
  2. If the ROM ships an AIDL BT service elsewhere, make sure it is started and declared
     in the vendor manifest.
  3. Add the missing sepolicy allow rules for the bluetooth domain.
- Acceptance test: Settings Bluetooth toggle stays ON, ``dumpsys bluetooth_manager``
  state ON, a headset can pair.

### 3. Sound effects crash

- Evidence: ``com.miui.misound`` dies with
  ``java.lang.RuntimeException: Cannot initialize effect engine for type:
  ec7178ec-e5e1-4432-a3f4-4657e6795210 Error: -3`` (AudioEffect). Vendor soundfx
  libraries are present, including ``/vendor/lib64/soundfx/libmisoundfx.so``.
- Fix options for v6: make the effect engine available (audio HAL/effect chain for the
  MIUI/Dolby effect UUID) or ship a misound build without the unsupported effect.
- Acceptance test: open the sound settings / play audio; no misound crash.

### 4. USB chooser popup missing

- Evidence: default ``sys.usb.config=adb``; ``svc usb setFunctions mtp`` works and Windows
  enumerates ``Xiaomi Pad 6`` as a WPD device while adb stays connected.
- So the gadget and MTP are fine; only the MIUI chooser dialog does not appear
  (``miui.usb.dialog=1``). The dialog is likely a SystemUI/MIUI plugin surface and may be a
  casualty of issue 1.
- Fix: re-check after issue 1 is fixed; otherwise find the component that hosts the
  MIUI USB dialog and repair/enable it.

## Kernel items already in this tree for v6

- KGSL cmdlist size clamp (4.19 UAPI compat) - verified.
- Everything else in docs/PORT_GATE.md (display, audio, sensors, camera, video gates).

## Update 2026-12-18 (P618-054): verified state after the software-decode experiment

| Item | State | Evidence |
| --- | --- | --- |
| Video decode (software) | WORKS | KSU module `pipa_sw_video_decode` v1.0 removes the QTI msm_vidc decoders from codec2; Vanced selected `c2.android.vp9.decoder` and rendered frames (Qin:41, Render:3) |
| YouTube playback | STILL ERRORS | ExoPlayer cannot create the audio sink (``Cannot create AudioTrack``) -> "tap to retry" |
| Sound / Dolby | NO AUDIO OUTPUT | audioserver only accepts AIDL `audio.core.IModule`; vendor HIDL audio@6.0 HAL SIGSEGVs when opened; `loadHwModule()` fails for primary/usbv2/r_submix; no AIDL audio HAL on any partition |
| Bluetooth | OFF, crash loop | Android 17 stack requires AIDL `IBluetoothHci`; only HIDL bluetooth@1.0 exists; BluetoothSystemServer crashes on enable |
| Sensors / DSP effects | BROKEN | ADSP fastrpc `No session available` (fastrpc.c:1730), tracked since P618-015 |
| Video decode (hardware) | NOT PORTED | Venus has VP9, but the vendor codec2 HAL needs the msm_vidc ABI (/dev/video32); full driver port (P618-053) |

What v6 must ship for audio/BT: an AIDL audio HAL (core + effect) and an AIDL Bluetooth
HCI HAL, or a vendor image whose HALs are AIDL. A HIDL-to-AIDL shim is possible in
principle but needs a full Android C++ toolchain and AIDL codegen, so it is not a KSU
module item.

Rollback for the video module: remove /data/adb/modules/pipa_sw_video_decode and reboot;
/vendor/etc/media_codecs_c2.xml returns to the stock QTI codec list.

## Sensors plan (2026-12-18): port the 4.19 SSC/fastrpc chain

State: there is no accelerometer as a direct IIO device; SSC runs on the DSP and the
userspace daemons reach it over fastrpc. `dumpsys sensorservice` reports "No Sensors on
the device". `fastrpc.c:1730` "No session available" means fastrpc_session_alloc() found
no free valid session.

Comparison 4.19 (downstream `adsprpc.c`) vs 6.18 (mainline `fastrpc.c`):
- 6.18 creates sessions only from `qcom,fastrpc-compute-cb` DT children
  (`fastrpc_cb_probe`, fastrpc.c:2758-2762). The pipa ADSP node has exactly 3 CBs and no
  `qcom,nsessions`, so the pool is 3, and every open of /dev/adsprpc-smd holds one until
  close (fastrpc.c:1728-1735). sscrpcd (2 processes), adsprpcd and adsprpcd_audiopd are
  >=4 concurrent consumers, so the pool is exhausted instantly (EBUSY lines appear the
  moment the CBs probe).
- 4.19 had 9 sessions ("8 compute, 1 cpz"), separate secure sessions, a reserved
  remoteheap shared-dma-pool assigned to `qcom,adsp-remoteheap-vmid = <22 37>`,
  PDR/service-locator PD attach for sensors/audio, and user-memory create_static.
  Stock SSC for sensors runs on SLPI, not ADSP.

Ranked experiments (cheapest first, each reversible):
1. DT `qcom,nsessions = <2>` on an ADSP compute-cb (6 sessions, cap 14) to remove EBUSY
   contention. Low risk.
2. Add the 12 MiB reserved heap + `memory-region` + `qcom,vmids = <22 37>` to the ADSP
   fastrpc node so create_static can assign the heap to the DSP. Medium risk.
3. PDR client for the sensor PD (pdr_interface) and gate attach on PD-up. Medium-high.
4. create_static honoring the vendor ION fd, and a legacy ION free-ioctl shim. Medium.
5. Secure CB fidelity and hyp_assign port: NOT portable cleanly with the current SMMU
   code; deprioritized.

Live checks without reboot: count /dev/adsprpc-smd holders under /proc/*/fd, kprobe
fastrpc_device_open / fastrpc_session_alloc / fastrpc_internal_invoke. Note: opening
/dev/adsprpc-smd from a shell can block, so use kprobes rather than a manual open.

