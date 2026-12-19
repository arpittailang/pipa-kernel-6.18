# Audio port: 4.19 vendor stack to the 6.18 kernel

Status: in progress. Kernel-side frontends are registered; the remaining gaps are
listed below in work order. See BOOT_LOG P618-065/066 for the live results and
P618-075 for the 24-bit packed word-size root cause.

## What the 4.19 side actually is

The 4.19 OSS drop (`_ref/pipa-419-oss`) does NOT contain the vendor audio stack:
no techpack/audio, no bolero/wcd938x/aw882xx sources. What ships is

- vendor kernel modules in `_ref/official_vendor/lib/modules`: `audio_q6`,
  `audio_q6_notifier`, `audio_q6_pdr`, `audio_afe`, `audio_afe_pd`, `audio_adm`,
  `audio_machine_kona`, `audio_aw882xx`, `audio_wcd938x`, `audio_wcd9xxx`,
  `audio_slimbus`, `audio_wcd_cpe`, `audio_apr`, `audio_bolero_cdc`,
  `audio_swr`, `audio_hdmi`, `audio_usf`, `audio_routing`, ...
- vendor userspace in `_ref/official_vendor`: the QTI audio HAL
  (`audio.primary.kona`, `audio.bluetooth`, `sound_trigger.primary.kona`),
  `acrohana` ACDB loader, mixer paths, and the Dolby/MiSound pieces
  (`etc/dolby`, `dolby/dms` HIDL 2.0 service, soundfx `libhwdap`,
  `libswdap`, `libmisoundfx`, ADSP `capi_v2_dap_cpdp.so`).

So a source-level port is impossible from OSS sources; the 6.18 port must
match the vendor userspace contract with upstream 6.18 drivers.

## What 6.18 already has

- `sound/soc/qcom/qdsp6`: q6core, q6afe, q6asm, q6adm, q6routing (APR path).
- `sound/soc/qcom/pipa.c` machine driver: WCD938x over SoundWire, RX/TX/VA
  macros, four AW88261 amps on tertiary TDM, tertiary TDM to the speakers.
- `sound/soc/codecs`: bolero, lpass-cdc, wcd938x, aw88261.
- The fastrpc compat layer now reaches the ADSP/SLPI vendor daemons
  (AEE_EALREADY / AEE_EINVALIDPROCESS fixes, P618-064).

## What is missing or different (in work order)

1. [done, P618-066] Frontend PCMs. The vendor HAL opens fixed PCM ids
   (`audio_platform_info.xml` pcm_ids: PCM 9 = MultiMedia5 low latency,
   PCM 7 = MultiMedia4 offload). The DTB cannot be rebuilt, so q6asm now
   registers all ten FE DAIs and `pipa.c` reorders/synthesizes the links.
2. [fixed, P618-066] TDM channel map: q6afe takes slot indices, not byte
   offsets; `{0, 4}` was out of range for a four-slot frame, now `{0, 1}`.
3. Amplifier parity with the vendor aw882xx driver. The upstream aw88261
   driver lacks the vendor controls used by mixer_paths ("TRH/TRL/TLH/TLL/
   BRH/BRL/BLH/BLL PCM Source", per-amp gains) and never programs
   `awinic,audio-channel` (DT assigns 0..3), so slot selection is left to the
   ACF profile. Default volume is 0 dB (`AW88261_VOL_DEFAULT_VALUE`).
4. Mixer control names: the vendor HAL sets `TERT_TDM_RX_0 Channels/Format/
   SampleRate` and `WSA_CDC_DMA_*`/`RX_CDC_DMA_*` names, while 6.18 exposes
   `TERTIARY_TDM_RX_0 ...` and `WSA_CODEC_DMA_*`/`RX_CODEC_DMA_*`. Routing
   names (`TERT_TDM_RX_0 Audio Mixer MultiMediaN`) do match. Either alias in
   the machine driver or overlay mixer_paths with a KSU module.
5. SLIMbus NGD: the stock SLIMbus controller (`audio_slimbus`) is absent from
   6.18; needed for BT audio over SLIM, not for the speaker path. Requires DT.
6. Dolby/MiSound. The stack lives entirely in vendor userspace plus the ADSP
   (DAP module). Kernel dependencies are the audio PD fastrpc chain (now
   working) and the q6/APR path. `resources` has no Dolby-named KSU module:
   `pipa_audio_effects_trim` only removes the effect that crashes
   com.miui.misound, and the A2DP policy bridge zip is labelled the
   user-validated Dolby BT fix by `port_vendor/build.prop:397` itself.

## 24-bit packed PCM word size (P618-075/076, fixed and verified)

The HAL always opens the FE as S24_3LE (3-byte packed).  The 4.19 vendor
driver (techpack msm-pcm-q6-v2.c) passed both bits_per_sample and
sample_word_size (24/24 for S24_3LE) to the ASM media-format V4/V5 and
enc-cfg V4/V5 commands, and opened the stream with the matching V4/V5 ids.
The 6.18 mainline q6asm only implemented the V2 media format, which has no
word-size field, so the DSP assumed 32-bit words and misread packed 24-bit
data (measured 4/3 consumption speed).  5c1f25da7 adds the V4/V5 structs
and ids (0x1320C / 0x13222), picks V5 when the ASM api_version >= 2 else V4,
and threads sample_word_size from hw_params through prepare.  Verified:
S24_3LE now consumes at real time.  S24_3LE must stay advertised: the HAL
does not fall back when it is removed.

## DSP calibration port for Dolby (P618-077, planned)

Goal: make the stock HyperOS Dolby DAP stack audible by porting the 4.19
calibration interface into the 6.18 q6dsp drivers (the MiSound/Dolby DSP
tuning needs the same path).

Userspace contract (observed on the running ROM; the audio HAL is 32-bit
and hosts the effects): libacdbloader.so opens /dev/msm_audio_cal and uses
the AUDIO_* ioctls from techpack include/uapi/linux/msm_audio_calibration.h
(AUDIO_ALLOCATE/PREPARE/SET/GET/POST_CALIBRATION plus RTAC).  libqtigef.so
is only a thin dlopen wrapper around the real GEF.

Kernel pieces to port (4.19 techpack reference):
1. dsp/audio_calibration.c + dsp/audio_cal_utils.c: misc device, cal type
   registration, block storage and ION/dma-buf import of the HAL buffers.
2. ADM cal callbacks (dsp/q6adm.c: send_adm_cal_block -> ADM PP params;
   COPP topology selection from the ADM topology cal block).
3. AFE/ASM cal callbacks (q6afe afe cal + topology, q6asm custom
   topology).
4. Machine driver registration in pipa.c.
Memory: cal blocks arrive as ION fds; mainline uses dma-buf and the tree
already carries include/uapi/linux/msm_ion.h compat.

Milestones:
M1 /dev/msm_audio_cal skeleton with allocate/prepare/set/get ioctls.
M2 ADM topology + audproc/audvol PP params wired into q6adm_open.
M3 Verify Dolby audibly (MiSound toggle) and keep BOOT_LOG updated.

## Implementation notes for the ADM custom topology step (P618-079)

Opcodes/structs from the 4.19 APR header (apr_audio-v2.h):
- ADM_CMD_SHARED_MEM_MAP_REGIONS 0x00010322, response 0x00010323,
  unmap 0x00010324.
- ADM_CMD_ADD_TOPOLOGIES 0x00010335 with
  `struct cmd_set_topologies { apr_hdr hdr; u32 payload_addr_lsw;
   u32 payload_addr_msw; u32 mem_map_handle; u32 payload_size; }`.

Steps in q6adm:
1. Register CORE_CUSTOM_TOPOLOGIES_CAL_TYPE (39) and store its block.
2. Before ADM_CMD_DEVICE_OPEN_V5, send the custom topology block: map the
   block's physical address with ADM_CMD_SHARED_MEM_MAP_REGIONS (model:
   q6asm.c mem_map_region / avs_cmd_shared_mem_map_regions), then
   ADM_CMD_ADD_TOPOLOGIES with that mem_map_handle and paddr.
3. Open the COPP with the cal topology; on any DSP error retry the open
   with the original topology so sound is never lost.

The physical address comes from the cal block's dma-buf sg table
(q6cal_block already keeps it in `paddr`).

## Verification method

- `/proc/asound/pcm` for PCM ids, `tinymix` for controls.
- kprobes on q6asm_dai_prepare/trigger, q6afe_port_start, q6adm_matrix_map and
  the aw88261 device ops while a sound is playing.
- logcat `audio_hw_*`, `EffectMiSound`, Dolby DMS logs.
