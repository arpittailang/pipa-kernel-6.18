# KSU module validation for the v6 ROM

Goal (owner): every KSU module baked into v6 must be validated as effective on the
pipa 6.18 kernel before the ROM is distributed, or be uninstalled/modified.

Validated on: 6.18.68-android16-6-g3a452cfdd7ca-Elaina-4k, KernelSU root, slot B.

## Validation matrix (2026-12-18)

| Module | Overlay applied? | Effective on this kernel? | Verdict | v6 action |
| --- | --- | --- | --- | --- |
| `pipa_pen_keyboard_hyperos_fix` v5.4 | /vendor idc+keylayout: YES (md5 match); /system_ext scripts: YES; /product device_features: NO (ROM reads yingtian.xml, no /product overlay) | Partially - pen/keyboard files active, service.sh running; 144 Hz entry not applied | PARTIAL | Fold the device_features change into the ROM itself; keep the rest |
| `pipa_charge_thermal_compat` v1.3 | n/a (service only) | NO - log repeats "battery cooling node unavailable"; kernel exposes only cpufreq-cpu0/4/7, kgsl, ath11k_thermal cooling devices | INEFFECTIVE | Add the battery cooling device in the kernel or drop the module |
| `pipa_bt_a2dp_primary_policy_v1_1` v1.1 | /vendor audio_policy_configuration.xml: YES (md5 match); system.prop values set | UNVERIFIED - Bluetooth is OFF (no AIDL BT HAL) and no audio output exists (no AIDL audio core module) | UNVERIFIED | Re-test only after BT + audio HAL work |
| `meta-overlayfs` v1.3.1 | Metamodule; manual seed caused a boot failure, supported-flow content had broken labels (EACCES) | NOT RELIABLE | DISABLED | Do not bake without a tested flow |
| `pipa_sw_video_decode` v1.0 (new, P618-054) | /vendor/etc/media_codecs_c2.xml: YES (bind mount from module files, vendor_configs_file context, survives reboot) | YES for video decode - Vanced selected `c2.android.vp9.decoder` and rendered frames after the QTI msm_vidc decoders were removed | PASS (decode) | Keep; fold the codec-XML change into the v6 ROM |

## Assurance checklist before a module is baked into a distributed v6

1. Overlay proof: for every overlaid file, md5 on device == md5 in the module.
2. Functional proof on the target kernel (not just "files are present").
3. No dependency on kernel nodes that do not exist (e.g. battery cooling device).
4. Rollback: module directory can be removed and the device boots without it.
5. Failure mode documented (what breaks if the module is missing or wrong).

Only modules passing all five go into v6. Current pass count: 1 of 5 fully for its
declared scope (`pipa_sw_video_decode`); the pen module passes 1/2/4/5 but not 2 for the
device_features part; a2dp passes 1/4/5 but not 2; thermal fails 2/3; meta-overlayfs fails 2/4.
