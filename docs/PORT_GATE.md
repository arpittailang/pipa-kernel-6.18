# PORT GATE - per-component decisions

Gate rules (from the owner's brief): research first (mainline > maintained 5.15+/6.x port >
forward-port 4.19), compatibility check, one owner per device/node, contain risk
(module + module param + graceful probe), give the ROM the node names it expects through
compat names/symlinks, record the result here.

Status values: GATE PASS = may enter an integration build; GATE HOLD = needs a test or a
decision; GATE FAIL = do not build.

## 1. GPU - KGSL (downstream MSM port)

- Source: 6.18 `drivers/gpu/msm` (existing port in this repo, derived from Qualcomm ACK),
  reference 4.19 MiCode `pipa-t-oss` `drivers/gpu/msm`.
- API fixes: already adapted to 6.18 (timer, dma_fence, DMA_BUF namespace).
- Conflicts: single owner of `/dev/kgsl-3d0`; no other GPU driver enabled.
- Load test: boots; GPU firmware loads; 0 CP protected-mode errors after the port fixes
  (P618-013). Open defect: vendor blobs block in waittimestamp (P618-028..030).
- 2026-12-18: ANR root cause localized (P618-037/038). The vendor's multi-IB
  `IOCTL_KGSL_GPU_COMMAND` submissions fail with -EFAULT because 6.18
  `kgsl_drawobj_cmd_add_cmdlist` uses `copy_struct_from_user()` (reads and zero-checks the
  bytes past `sizeof(struct kgsl_command_object)` when `cmdsize` is larger), while 4.19
  `kgsl_copy_from_user()` copied only `min(cmdmsize, sizeof(obj))` and never read the tail.
  Single-IB submits (cmdsize=32) succeed, multi-IB (64/96/128/160) always fail. The vendor
  then waits forever on the timestamp it never got.
- Change under test: clamp `size` to `sizeof(struct kgsl_command_object)` in
  `kgsl_drawobj_cmd_add_cmdlist` (restores 4.19 semantics, stride unchanged). Built via CI,
  flash slot B, verify the -EFAULT disappears in a p24-style capture. One KGSL change only.
- Result 2026-12-18 (P618-040): PASS. CI build 8ee4a137d (Image 5192bd31...), flashed slot B
  (boot_b_8ee4a137d dd8c5bde...). p25 capture: every multi-IB submission (64/2, 96/3, 128/4,
  160/5) now returns 0; zero -EFAULT; zero stuck waits; owner confirmed Control Center works.
- Gate: PASS for the cmdlist size-compat change. Remaining KGSL items (memlist/synclist tail
  check, dispatcher/preemption differences) stay HOLD as separate one-change builds.

## 2. ADSP RPC - fastrpc compat vs downstream adsprpc

- Source: mainline/ACK `drivers/misc/fastrpc.c` extended with a downstream-compat node
  (`adsprpc-smd`), rather than forward-porting 4.19 `drivers/char/adsprpc.c`.
- Reason: upstream fastrpc is the maintained driver; the 4.19 driver depends on ION,
  PDR/service-locator, PIL and SMD APIs that no longer exist.
- Conflicts: one owner of `/dev/adsprpc-smd` (fastrpc). No downstream adsprpc built.
- ROM expectations: ION heaps, `boot_adsp` sysfs, PDR sensor PD, GETPERF ioctl.
- Load test: nodes exist, ADSP runs, attach pd=2 EPERM / pd=0 0x8000041a
  (P618-016/025). Gate: HOLD - create_static heap and PDR client are unproven.

## 3. Video - Venus vs downstream vidc/CVP

- Source: mainline `drivers/media/platform/qcom/venus` (6.18), modules venus-core/
  dec/enc + videocc. Downstream `msm_vidc`/CVP not ported.
- Conflicts: `/dev/video*` minors owned by venus; ROM HAL hardcodes /dev/video32/33.
- ROM node strategy: compat symlinks video32->video0, video33->video1 tested at runtime
  and did NOT fix C2 init (P618-026); the failure precedes device open.
- Load test: modules load, video0/1 exist. Gate: HOLD - C2 init root cause unknown.

## 4. Camera - CAMSS vs Spectra

- Source: mainline CAMSS exists for SM8250 but `CONFIG_VIDEO_QCOM_CAMSS` is not set;
  no downstream Spectra driver in the 6.18 tree.
- Conflicts: CAMSS and Spectra would own the same camera DT nodes; exactly one may be
  chosen. The ROM provider is CamX (downstream CSL ABI), which CAMSS does not serve.
- Effort estimate needed from the owner before starting a Spectra 6.x port.
- Load test: none. Gate: HOLD (effort decision).

## 5. Display - mainline DPU vs SDE

- Source: mainline `drivers/gpu/drm/msm` DPU/DSI + nt36532 panel. SDE techpack not ported.
- Conflicts: one owner of `/dev/dri/card0` (msm_drm); simpledrm disabled.
- ROM expectations (SDE properties/ioctls/sysfs) documented in
  `COCO_ROM_419_COMPAT_MATRIX.md` section 1. Only properties A4 proves the composer needs
  should be implemented.
- Load test: boots 1800x2880@120, no GPU/DPU faults in steady state. Gate: HOLD -
  DSC width fix (B1) and composer ABI evidence pending.

## 6. Audio - SoundWire/WCD938x/pipa card vs kona CLO audio

- Source: 6.18 `sound/soc/qcom` (pipa card, SM8250 machine, WCD938x on SoundWire,
  LPASS macros, AW88261) + q6 APM/ASM/AFE/ADM.
- Conflicts: one ALSA card; vendor HALs expect the kona control names. WSA881x/WSA
  macro and SLIMbus NGD are not enabled; verify the actual board codec before enabling.
- Load test: card registers; no playback test yet. Gate: HOLD.

## 7. Sensors - SSC/adsprpc sensor PD

- Source: no SSC driver in 6.18; sensor path rides on ADSP firmware + fastrpc.
- Conflicts: `/dev/sensors` would be owned by SSC if ported; not present now.
- Load test: `No Sensors on the device`. Gate: HOLD (PDR + heap + ION pieces).
