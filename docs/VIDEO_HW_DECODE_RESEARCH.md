# Hardware video decode on pipa 6.18 - research findings and plan

Date: 2026-12-19.  Scope: how to get real 4K hardware video decode for NewPipe
and the stock codec2 HAL on the mainline 6.18 port.  This document records the
three-agent deep research so a later session does not need to repeat it.

Status of the tablet at the time: software decode only, NewPipe 4K plays with
`c2.android.vp9.decoder` (~170 frames dropped per 5 s, render ~116 ms/frame,
decode ~22 ms/frame).  A KSU module `pipa_sw_video_decode` (installed in
P618-054) bind-mounts a codec XML without QTI decoders over
`/vendor/etc/media_codecs_c2.xml`; rollback = remove the module and reboot.

## 1. Why there is no hardware decode today

- The vendor codec2 HAL (`media.hwcodec`, `/vendor/bin/hw/vendor.qti.media.c2@1.0-service`)
  opens the downstream `msm_vidc` V4L2 nodes `/dev/video32` (decode) and
  `/dev/video33` (encode).
- The 6.18 kernel only has mainline Venus at `/dev/video0`/`/dev/video1`
  (`drivers/media/platform/qcom/venus`), a different interface.
- Both msm_vidc and Venus bind the same hardware node at `0xaa00000` and use
  the same PAS id 9 firmware ("venus.mdt"), so they are mutually exclusive.

## 2. Venus baseline on this device (agent C)

VERIFIED in source and on the device (read-only):
- SM8250 config: HFI 6XX, VPU IRIS2, 4 VPP pipes
  (`drivers/media/platform/qcom/venus/core.c:1037-1067`).
- Decode codecs: H264, HEVC, VP8, VP9, MPEG2 (`hfi_platform_v6.c:259-271`).
- VP9 caps: 8192x8192, 138240 MB/frame, 7833600 MB/s, 960 fps static
  (`hfi_platform_v6.c:90-97`); runtime caps are re-read from firmware.  4K60 is
  ~26% of the bandwidth cap, so 4K VP9 is within the driver's envelope.
- `/dev/video0` (decoder) and `/dev/video1` (encoder) exist, the venus firmware
  loads at probe without errors; firmware is on the device in
  `/vendor/firmware` and `/vendor/firmware_mnt/image` (venus.mdt + segments).
- No userspace process uses Venus; no Venus-backed codec2 component exists.

## 3. What the vendor codec2 HAL needs (agent B)

Nodes: `/dev/video32` decode, `/dev/video33` encode (hardcoded).

Ioctls issued (all also implemented by Venus):
QUERYCAP, ENUM_FMT, ENUM_FRAMESIZES, G_FMT, S_FMT, REQBUFS, QBUF, DQBUF,
STREAMON/OFF, S_CTRL/G_CTRL, QUERYCTRL/QUERYMENU, SUBSCRIBE/UNSUBSCRIBE_EVENT,
DQEVENT, DECODER_CMD.

Key semantics:
- `REQBUFS` always `V4L2_MEMORY_USERPTR`, 64 buffers per queue.  Buffer fds are
  passed in `v4l2_plane.reserved[]` (`MSM_VIDC_BUFFER_FD`, data offset, input
  tags, compression ratio).  Plane lengths are 4K aligned.
- Compressed VP9 fourcc `'VP90'`.  Capture: `'Q128'` (NV12 UBWC) / `'Q12A'`
  (TP10 UBWC), optionally `'NV12'` / `'QP10'` linear.
- It subscribes to eight private events `0x08001001..0x0800100a`; failure to
  subscribe is fatal to component init.
- It sets ~26 private `V4L2_CID_MPEG_VIDC_*` controls (base inferred
  `0x00992000`): stream output mode, sync frame decode, secure, extradata,
  low-latency mode/hint, operating rate, priority, frame rate, HDR static
  info, superframe, temporal layers, LTR, buffer size limit, color space,
  grid, blur, quality, skip ratios, bitrate mode, base layer id, decode order,
  intra refresh, thumbnail.  Standard ids are also used (rotate, min buffers,
  B-frames, GOP, bitrate, HEVC/H264 profile-level, etc.).

Mapping against Venus - the ioctl vocabulary is covered, the semantics are not:

| HAL requirement | Venus | Gap |
|---|---|---|
| `/dev/video32` node | `/dev/video0` dynamic | proxy node needed |
| USERPTR queues (fd in reserved[]) | DMABUF/MMAP only | translate USERPTR -> DMABUF |
| multi-plane + metadata plane | single-plane formats | plane merge/split |
| 26 private controls | standard controls only | emulate/ignore |
| 8 private events | EOS/source-change/ctrl only | event state machine |
| secure session | not supported | cannot shim |
| UBWC fourccs 'Q128'/'Q12A' | QC08C/QC10C | fourcc/stride mapping |

## 4. msm_vidc port assessment (agent A)

Driver drop: `_ref/pipa-419-oss/techpack/video/msm/vidc`, 44 files (24 .c,
20 .h), 35,735 lines (30,885 in .c).  Module `msm-vidc.ko`, built with
`CONFIG_MSM_VIDC_V4L2` (kona config).  Platform compatible `qcom,msm-vidc`,
SM8250 data `kona_data`, `VPU_VERSION_IRIS2`.

Dependency status against 6.18:

| Dependency | 6.18 | Work |
|---|---|---|
| legacy ION alloc (`msm_smem.c:401`) | absent | use dma-heap; no secure heap exists |
| dma-buf attach/map | present | drop two absent DMA attrs |
| `msm_dma_iommu_mapping.h`, `iommu_dma_enable_best_fit_algo` | absent | drop |
| `asm/memory.h`, `phys_to_virt` | absent | include fixes |
| `msm_iommu_get_ctx` global CB list | absent | of_find_device_by_node + iommu domain |
| msm-bus (`msm-bus.h`) | absent | interconnect (icc_get/icc_set_bw); venus DT already has paths |
| cx_ipeak | absent | stub |
| fastcvpd | absent | stub (CVP only) |
| `subsystem_get_with_fwname` / `subsystem_crashed` | absent | qcom_mdt_load + qcom_scm_pas_auth_and_reset(9), like `venus/firmware.c` |
| `scm_call2` | absent | qcom_scm_mem_protect_video_var |
| coresight STM | absent | stub |
| `pm_qos_add_request` | renamed | cpu_latency_qos_* |
| V4L2/VB2 (37 functions) | present | field fixes, `q->owner`, CONFIG_VIDEO_FIXED_MINOR_RANGES for minor 32 |
| `media/msm_vidc_private.h`, `msm_vidc_utils.h`, `msm_media_info.h`, trace events | absent | **Stage 0: recover from vendor source/HAL** |

DT differences (stock 4.19 DTB from vendor_boot):
- `/soc/qcom,vidc@aa00000`, reg 0xaa00000+0x100000, IRQ SPI 174.
- Four SMMU context banks: venus_ns SID 0x2100, sec_bitstream 0x2101 (VMID 9),
  sec_pixel 0x2103 (VMID 10), sec_non_pixel 0x2104 (VMID 11), with address
  pools (ns: 0x25800000 + 0xba800000).
- GDSC supplies mvs0c/mvs0, clocks gcc_video_axi0/core/vcodec at
  240/338/366/444 MHz, separate PIL node `qcom,venus@aab0000`
  (`pil-tz-generic`, firmware-name venus, PAS 9, 5 MB at 0x86e00000).
- 6.18 has the same node owned by Venus (power-domains videocc GDSCs, single
  iommu 0x2100, same 5 MB memory region).

Firmware: both drivers request `venus.mdt` + segments; present on the device
under `/vendor/firmware_mnt/image` (and copies in `/vendor/firmware`).  Not in
`firmware-pipa` (which only has dsp and gpu).

## 5. Recommendation and plan

Two viable routes.  Research recommends the shim first because Venus already
works and the shim is ~2.5-5k lines versus a 35.7k-line driver port.

### Route A (recommended first): Venus-backed V4L2 proxy for /dev/video32

Kernel-side proxy that registers `/dev/video32/33` and translates to Venus M2M:
1. node/session multiplexing (~200-400 lines),
2. format translation incl. UBWC fourcc/stride (~300-600),
3. buffer translation USERPTR -> DMABUF, fd from reserved[], metadata plane
   handling, timestamps/flags (~500-1000),
4. control table - real semantics only for SECURE/EXTRADATA/STREAM_OUTPUT/DPB,
   ignore the rest (~400-800),
5. private event emulation (source change, insufficient/sufficient, EOS,
   buffer-reference release) (~600-1200, highest risk),
6. flush/reconfig/stop sequencing (~400-800).

First prototype milestone: a VP9 1080p non-secure session where the HAL
subscribes to all eight events, receives synthesised events, decodes frames
and renders them.  Limits: no secure/DRM playback, reduced metadata
(HDR static info, per-frame metadata) unless synthesised.

### Route B (fallback / for secure and full metadata): port msm_vidc

Stages:
- Stage 0: recover `media/msm_vidc_private.h`, `media/msm_vidc_utils.h`,
  `media/msm_media_info.h`, `trace/events/msm_vidc_events.h` from the vendor
  source or HAL; add Kconfig/Makefile.
- Stage a: compile `msm-vidc.ko` against 6.18 with the dependency table above
  stubbed (no DT, no firmware).
- Stage b: DT node with downstream compatibles, four context banks,
  interconnect/PD translation; `/dev/video32/33/34` probe and QUERYCAP.
- Stage c: HFI firmware boot (`venus.mdt` from `/vendor/firmware_mnt/image`,
  5 MB `video_mem` at 0x86e00000, PAS 9 auth/reset, IRQ 174).
- Stage d: decode with the vendor HAL; secure path needs a secure dma-heap
  and TZ assignment that 6.18 lacks.

Top risks: missing UAPI headers (silent control-ID mismatch), Venus must be
disabled (no coexistence), no secure buffer path, V4L2/vb2 drift, secure SMMU
context-bank setup not expressible with mainline arm-smmu-qcom, HFI IOVA
assumptions untested until Stage c.

## 6. Sources

- `/dev/video*` map and decoder stats: `out/p618-082/newpipe4k.log`,
  `out/p618-082/media_player.txt`.
- 4.19 driver: `_ref/pipa-419-oss/techpack/video/msm/vidc`.
- Vendor HAL libs: `_ref/official_vendor/lib{,64}/libqcodec2_v4l2codec.so`.
- 6.18 Venus: `pipa-kernel-6.18/drivers/media/platform/qcom/venus`.
- Earlier notes: `docs/419_VS_618_KERNEL_COMPARISON.md`,
  `docs/COCO_ROM_419_COMPAT_MATRIX.md`, `docs/COCO_ROM_V6_FIX_PLAN.md`,
  `docs/KSU_MODULES_V6.md`, BOOT_LOG P618-012/016/020/026/053/054.

## 7. Update 2026-12-20 - external research done, fastest path identified

Web/GitHub research was done before any port work (per owner directive).
Conclusion: do not port msm_vidc for the first fix. The fastest path to
hardware decode is to replace the QTI Codec2 HAL with AOSP `v4l2_codec2`
(`c2.v4l2.*`), which is a Codec2 front-end for the standard stateful V4L2
decoder API that Venus implements.

Ranked options (evidence in the links):

| # | Path | Effort | Why |
|---|---|---|---|
| 1 | `v4l2_codec2` store + `media.c2@1.x-service-v4l2` | days | No kernel work; Venus provides `V4L2_CAP_VIDEO_M2M_MPLANE` + `V4L2_EVENT_SOURCE_CHANGE`; already deployed on LineageOS mainline Qualcomm (sm8550/sm8750) |
| 2 | Check the `mengguizzz` pipa mainline-Android ACK repos | 1 day | Claim HW Venus codec + Widevine on 6.12, but no userspace diff published - unproven |
| 3 | FFmpeg Codec2 HAL on `v4l2m2m` | 1-2 weeks | `android_external_ffmpeg_codec2` exists; v4l2m2m proven on Venus |
| 4 | QTI HAL + V4L2 proxy shim on Venus | 3-6 weeks | No prior art; must fake msm_vidc controls/events/USERPTR semantics |
| 5 | Forward-port msm_vidc | 2-4 months | `qualcomm-linux/video-driver` is 6.12-ported but has no kona/SM8250 platform |

Key sources:
- AOSP `external/v4l2_codec2` README (build targets
  `android.hardware.media.c2@1.0-service-v4l2` + `libc2plugin_store`,
  media_codecs_c2.xml, seccomp policy, props
  `ro.vendor.v4l2_codec2.*`, `debug.stagefright.c2-poolmask`,
  /dev/video* 0600 media media, service SELinux label mediacodec_exec).
- LineageOS mainline common v4l2_codec2 config:
  https://github.com/LineageOS/android_device_mainline_common/commit/57e1c519d7282e9cdb789b4ee02c8fd8e6b02fc7
  and topic v4l2-codec2-mainline on review.lineageos.org.
- LineageOS v4l2_codec2 fork (HEVC/AV1, capture-format preference):
  https://github.com/LineageOS/android_external_v4l2_codec2
- SM8250 Venus v4l2m2m results (1080p30 H.264/HEVC/VP9 bit-exact):
  https://lkml.iu.edu/2612.1/10996.html
- Venus VP9 IRIS2 EOS fix (6.18-era):
  https://patchew.org/linux/20251125-venus-vp9-fix-v2-1-8bfcea128b95@oss.qualcomm.com/
- Venus seek/drain fix (tested on SM8250, not in 6.18 yet):
  https://lkml.iu.edu/2612.1/10996.html
- msm_vidc private ABI documentation:
  https://github.com/Re-s/droidspaces-media-decode
- QTI Codec2 only seen working on downstream msm_vidc, e.g.
  https://forum.sailfishos.org/t/xperia-10-v-zambezi-enabling-all-cameras-hardware-video-on-sailfish-os/35811
- pipa mainline ACK experiments:
  https://github.com/mengguizzz/xiaomi-pipa-mainline-android_ack6.12.x ,
  https://github.com/mengguizzz/pipa-mainline-ack6.18 ,
  https://github.com/mengguizzz/pipa-linux-6.12-bringup

### Plan (v4l2_codec2 route)

- Phase 1: build `libc2plugin_store` (+ the `-v4l2` service) for arm64
  against the device's AOSP 17 codec2 framework libs; deploy with a KSU
  module, XML with c2.v4l2.* only, and de-rank/remove c2.qti.*.
- Phase 2: verify with `dumpsys media.player`/codec2 that c2.v4l2 components
  list and that Venus decodes a 1080p H.264/VP9 file.
- Phase 3: NewPipe 4K; tune alignment/dynamic resolution if needed.
- The QTI HAL stays in place (unused) so nothing regresses; rollback is the
  KSU module.

### Owner directives recorded this session

- Do not roll back kernel changes on failure; fix forward on 6.18.
- On a bootloop, read pstore/ramoops through adb (recovery) instead of
  restoring a backup boot image; restore only when the log cannot be read.
- One change per test; log hypothesis/prediction/result in BOOT_LOG.md
  before and after each build.
- Before porting a 4.19 feature, do a web/GitHub search for an existing
  solution and publish the research in docs/.

### Deployment scaffold

`resources/ksu-modules/current/pipa_v4l2_codec2` holds the ready-to-fill KSU
module (module.prop, service.sh, media_codecs_c2_v4l2.xml with c2.v4l2 avc/
hevc/vp8/vp9 decoders). It is inert until the arm64 binaries exist; service.sh
bind-mounts the XML and starts `android.hardware.media.c2@1.2-service-v4l2`
from files/bin/hw with files/lib64 on LD_LIBRARY_PATH. Disable
pipa_sw_video_decode while it is active (both mount the same XML).

### Build reality check

plugin_store/Android.bp needs libchrome, libstagefright_{foundation,
bufferqueue_helper,bufferpool@1.0}, libui, libhidlbase, libnativewindow,
libhardware, libcutils, liblog + codec2 headers. A manual cross-build means
sparse-cloning those AOSP header repos and linking against the device libs
under /system/lib64 and /vendor/lib64; a full AOSP tree is not available
here. That is the next session-sized task.

### Dependency scope for libc2plugin_store (2026-12-20)

Sources: plugin_store/{DmabufHelpers,V4L2PluginStore,VendorAllocatorLoader}.cpp
plus the components/ and v4l2/ sources it instantiates.

AOSP headers needed at build time (sparse clones):
- frameworks/av/media/codec2/{core,vndk,sdl,hidl}/include
- frameworks/av/media/libstagefright/foundation/include
  (+ bufferpool: bufferpool/BufferPoolTypes.h)
- system/core/{libutils,libcutils,libsystem}/include, system/logging/liblog/include
- frameworks/native/libs/{ui,nativewindow,arect}/include
- hardware/interfaces: graphics/common/1.0, graphics/bufferqueue/2.0, media/c2/1.{0,2}
- hardware/libhardware/include
- external/{libchrome,libyuv,minijail}

Link targets that already exist on the tablet (verified):
libchrome.so, libyuv.so, libcodec2_vndk.so, libstagefright_foundation.so,
libstagefright_bufferqueue_helper.so, libui.so, libhidlbase.so,
libnativewindow.so, libhardware.so, libcutils.so, libminijail.so, liblog.so,
android.hardware.graphics.{bufferqueue@2.0,common@1.0}.so.
Missing: libstagefright_bufferpool@1.0 (store), libcodec2_hidl_plugin
(service only).

Key simplification: the store is a shared library, so undefined framework
symbols are allowed at link time and resolve against the device libraries at
load time. The build only needs headers plus the NDK sysroot; no device .so
files have to be shipped to CI. The service binary additionally needs
libcodec2_hidl_plugin, which has to be built from source.

### Build pipeline status (2026-12-20)

- `.github/workflows/v4l2-codec2.yml` cross-builds `libc2plugin_store.so`:
  pushes to `v4l2-build` trigger it, and it publishes the artifacts (or the
  failure log) to the `v4l2-output` branch.
  `git fetch origin v4l2-output` then `git show FETCH_HEAD:v4l2-out/...`.
- First run (642129183) failed at the very first step only because the
  scripts lost their executable bit in the Windows checkout
  (`./scripts/v4l2-codec2/fetch-aosp.sh: Permission denied`). Fixed by
  invoking them through `bash` in the workflow and restoring the +x mode in
  git (`update-index --chmod=+x`).
- The next run will surface the first real compile errors of the draft build
  script; fix them iteratively from the published build.log.

### Build iterations log (do not repeat these)

All builds run in GitHub Actions `v4l2_codec2 build`; the failure log is
published to `v4l2-output:v4l2-out/build.log`. Each row is one CI run.

| symptom | cause | fix |
| --- | --- | --- |
| `Permission denied` on the scripts | Windows checkout lost the +x bit | invoke via `bash`, `git update-index --chmod=+x` |
| `SimpleC2Interface.h` missing | it lives in `frameworks/av/media/codec2/components/base/include` | add that include dir |
| `math/HashCombine.h` missing | `frameworks/native/libs/math/include` | add include dir |
| `log/log.h` missing | we cloned `system/logging`, so it is `logging/liblog/include` | fix include path |
| `android/hardware/graphics/common/1.0/types.h` missing | hardware/interfaces ships only `.hal`; C++ headers are generated | build hidl-gen and generate headers |
| `nativebase/nativebase.h`, `media/stagefright/foundation/*`, `android-base/unique_fd.h` missing | more AOSP include roots | add `native/libs/nativebase/include`, `av/media/libstagefright/include`, `core/libbase/include` |
| host `hidl-gen` build: `gtest`, fuzzer, benchmark, windows sources | `libbase/*.cpp` glob pulled non-library files | explicit source allowlist (skip tests/fuzzer/benchmark/utf8) |
| host `hidl-gen` build: `string_view::starts_with` | AOSP libbase needs C++20 | `-std=c++20` for the host tool |
| host `hidl-gen` build: `std::optional`, `std::find`, `strlen`, `atomic_int` | AOSP relies on transitive includes from libc++ | force-include `algorithm cstdint cstring memory optional string vector atomic stdatomic.h` |
| host `hidl-gen` build: `__builtin_available` unknown | clang-only builtin used by libbase | `-D'__builtin_available(...)=1'` |
| host `hidl-gen` link: `FQName`, `StringHelper` undefined | their .cpp files are in `utils/`, not the root | compile all hidl-gen sources recursively |
| host `hidl-gen` link: `parseFile`, `parseExpression` undefined | they are defined in the *c2hal* lexer | compile only hidl-gen sources, exclude `c2hal/`, `hidl2aidl/`, `lint/`, `metadata/` |
| host `hidl-gen` link: `__android_log_*`, `posix_strerror_r` undefined | host liblog is Android-specific | local compat stubs in `compat.cpp` with the exact prototypes from `android/log.h` |
| hidl-gen runtime: `android.hidl.base@1.0` path `/base/1.0` not found | staging symlink pointed one level too deep | `stage/base -> libhidl/.../transport/base` |
| hidl-gen runtime: bufferqueue imports `graphics.common@1.2` | not staged | stage and generate `graphics.common@1.2` before bufferqueue |

Current state: the host `hidl-gen` compiles and runs in CI; the remaining
work is generating the header set and then compiling
`libc2plugin_store.so` itself.

### Offline include-closure check (2026-12-20, no CI round trips)

Method: partial sparse clones of the same AOSP repos (`--depth 1
--filter=blob:none`) locally, then a recursive resolver that mirrors the
include roots of `build.sh` over every compiled `.cpp` and every header it
transitively includes (script kept in the temp dir, `v4l2_closure.py`). It
skips platform-conditional includes (`OS_WIN`/`OS_MAC`/`OS_IOS`/`OS_FUCHSIA`,
`#if 0`) and filters standard C/C++ and NDK headers. Every missing header is
reported in one pass instead of one CI run per header.

Findings fixed in this round (each was a real missing root, not a guess):

| missing header | real location on AOSP main | fix |
| --- | --- | --- |
| `android-base/*` | `system/libbase/include` (not `system/core/libbase`) | add `-I$AOSP/libbase/include` |
| `fmq/MQDescriptorBase.h` | `system/libfmq/base/fmq` | add `-I$AOSP/libfmq/base` |
| `media/stagefright/foundation/*` | moved to `frameworks/av/media/module/foundation/include` | add that root |
| `bufferpool/BufferPoolTypes.h` | `frameworks/av/media/module/bufferpool/1.0/include` | add root + stage HIDL `media/bufferpool/1.0` |
| `codec2/hidl/*/InputBufferManager.h` | moved under `av/media/codec2/hal/hidl/...` | fix both roots |
| `C2BlockInternal.h`, `Codec2Mapper.h` | `codec2/vndk/internal`, `codec2/sfplugin/utils` | add roots |
| `media/hardware/VideoAPI.h` | `frameworks/native/headers/media_plugin` | add root |
| `aidl/android/hardware/graphics/common/*.h` | defined in `hardware/interfaces/.../graphics/common/aidl`; the SDK `aidl` binary emits the legacy namespace and Parcelable classes, libui expects `aidl::` aggregates | `scripts/v4l2-codec2/gen-aidl-stubs.py` generates them from the .aidl definitions |
| `binder/*`, `android/binder_*` | `frameworks/native/libs/binder` (+ ndk include_cpp/include_ndk/include_platform) | add roots |
| `testing/gtest/include/gtest/gtest_prod.h` | shim | copy the `FRIEND_TEST` shim there |

Remaining unresolved after the fixes are only platform false positives that
the real compiler never takes: `intrin.h`/`sal.h` (MSVC), 
`sanitizer/msan_interface.h` (MSan), plus the HIDL headers that CI generates
with `hidl-gen` (`android.hardware.graphics.*`, `media.bufferpool`,
`media.c2`). `android/fdsan.h` comes from the NDK sysroot.

### Milestone: libc2plugin_store.so builds (2026-12-20)

The v4l2-codec2 workflow produced its first artifact at commit `c10c94285`:
`v4l2-out/libc2plugin_store.so` (sha256 `24cece05...`). The final blockers
were the NDK API clamp (requesting an API level the NDK does not ship loses
`crtbegin_so.o`, `crtend_so.o` and `-llog` in one go, because all three live
in the per-API sysroot lib dir) and the consolidated v4l2 source patch.

### Community solution found (2026-12-20 web/GitHub research)

- **LineageOS already ships v4l2_codec2 as the codec2 HAL on mainline
  Qualcomm kernels** (`device_mainline_qcom-common`, topic
  `v4l2-codec2-mainline`, merged 2026-06): sm8550/sm8750 device configs with
  `media_codecs_c2.xml`, properties
  `ro.vendor.v4l2_codec2.decoder.supported.{av1,h264,hevc,vp9}=true`,
  `debug.stagefright.c2-poolmask=0x1f50000`, and
  `TARGET_V4L2_CODEC2_USE_EXAMPLE_CONFIGURATION := false`.
- Critically, LineageOS **switched the HAL to AIDL**
  (`mainline/common: v4l2_codec2: Switch to aidl hal`). Their fork
  `LineageOS/android_external_v4l2_codec2` (lineage-24.0) builds
  `android.hardware.media.c2-service-v4l2` against `codec2/aidl/ComponentStore.h`
  and registers `android.hardware.media.c2.IComponentStore/default` through
  `AServiceManager_addService`. Android 17's framework is AIDL codec2 (the
  stock QTI service registers `/software` on the same interface), which is
  why the AOSP-main HIDL 1.2 service can never be picked up by it.
- `drivers/media/platform/qcom/venus/vdec.c` in our 6.18 tree already
  contains the SM8250/IRIS2 VP9 EOS quirk (`IS_IRIS2 && fw <= 1.0.87 ->
  NULL EOS addr`, vdec.c:571) - no port needed there.
- Independent proof that Venus V4L2 stateful decode is usable for
  H.264/HEVC/VP9/VP8/AV1: the `Re-s/droidspaces-media-decode` VA-API driver
  drives the Qualcomm V4L2 decoder directly and reports byte-identical
  output to software decode for those codecs.

Consequence: the build target should move from AOSP main (HIDL 1.2) to the
LineageOS fork (AIDL), mirroring their device configuration, instead of
trying to deploy the HIDL service.

### Service executable closure (next milestone, prepared offline)

Mirror of the include roots over `service/service.cpp` plus the codec2 HAL
plugin/common/utils sources. Extra roots required beyond the store build:
`av/media/codec2/hal/common/include`, `libhwbinder/include`, and
`av/media/module/minijail` (`minijail.h` lives in frameworks/av, not in
external/minijail). Service sources: `service/service.cpp`,
`hal/plugin/{DefaultFilterPlugin,FilterWrapper}.cpp`,
`hal/hidl/{1.0,1.2}/utils/*.cpp`, `hal/common/*.cpp`. The executable links
against empty stub libraries for DT_NEEDED entries (the device provides the
real `.so` files) with `--unresolved-symbols=ignore-all`. Deployment still
needs an init rc, sepolicy and a codec2 XML.

### Current state (2026-12-21, P618-124)

- Kernel decode is proven standalone. The userspace bring-up with patches
  0001-0009 decodes and displays frames; the display is corrupted.
- Corrected gralloc layout (AHardwareBuffer probes, format YCBCR_420_888):
  - decoder usage 0x400900 (VIDEO_DECODER|GPU_SAMPLED|COMPOSER_OVERLAY):
    stride = width for 1920/3840 (1080->1088, 1440->1472, 2048->2304,
    2560->2816, 4096->4096), 3 planes.
  - encoder usage 0x10100: stride = ALIGN(width, 512) (the earlier probe).
  - IMPLEMENTATION_DEFINED with decoder usage: RGBA/AB24, rowStride = width*4.
- Patch 0010 (512-aligned S_FMT width) is wrong for 1080p (2048 requested ->
  gralloc stride 2304 vs Venus bytesperline 2048) and unnecessary for 4K
  (3840/4096 already match). Revert it.
- Open issue: the output surface buffers are AB24/RGBA (SF dump req fmt 1,
  fourcc 875708993/0, stride 7680) even though the decoder requests
  YCBCR_420_888 (35); the diag build logs "invalid layout: lockYCbCr" and
  "capture block ... map failed". Next: log the HAL _allocate format and the
  dequeued GraphicBuffer format/stride to find where the format becomes AB24.
- Poolmask: 0xfc0000 (BLOB bit set) is required with the v4l2 store active;
  0x170000 (BLOB clear -> ION) breaks linear allocations (AAC init failure).
- Preflight tree note: v4l2/V4L2Decoder.cpp was clobbered to a stub by a
  broken session; reset the tree and re-apply patches before building.

