# ADM custom topology: ground truth from the stock 4.19 stack

Status: research complete (P618-090). This settles the question that drove
P618-079..089: what the ADM's `ADD_TOPOLOGIES` payload is built from.

**Answer: on this device the ADM never receives `ADM_CMD_ADD_TOPOLOGIES` at
all.** The stock 4.19 stack does not send it, and the MiSound topology is
already inside the ADSP firmware's own registry. The port's ADD path is not
stock behavior and has been the direct cause of every ADM wedge.

All paths below are relative to `D:\KiloCode\Pipa`.

## Artifacts (stock, from the official HyperOS images)

| artifact | path | sha256 |
| --- | --- | --- |
| ADM driver (4.19 vendor .ko) | `_ref/official_vendor/lib/modules/audio_q6.ko` | `dae03b730d912d8c4ed987cb9f93ad58643ae2cbea65b275cfeb063475e830a1` |
| ACDB loader (userspace) | `_ref/official_vendor/lib64/libacdbloader.so` | `e93383cdd668c0fec28789f8831438ddbb81231b6969915fcc50bc677e31a07f` |
| ACDB data | `_ref/official_vendor/etc/acdbdata/Forte/Forte_Global_cal.acdb` | `76bfc6334edd743b209780360f1caad6b7afca0e4ec42af85b8ae22bb33409d6` |

The 4.19 audio stack is closed-source vendor code: the OSS tree
(`_ref/pipa-419-oss`) has no `techpack/audio`. `audio_q6.ko` is not stripped
and keeps its full `.symtab`, so function names are ground truth.

## Evidence 1 - cal type to ADM cal index mapping (stock `get_cal_type_index`)

`get_cal_type_index` (`audio_q6.ko` .text+0xcb50, 148 bytes) is a jump table
over cal types 10..50 (index = type - 10). The table lives in `.rodata`
(relocation at .text+0xcb60 -> .rodata+0x5a9, 41 bytes):

```
00 19 02 10 10 10 10 10 10 10 10 10 10 10 10 10 10 10 04 10 06
10 10 10 10 10 10 10 10 10 08 10 10 10 10 10 10 10 0a 0c 0e
```

Decoded:

| cal type | ADM index | cal type | ADM index |
| --- | --- | --- | --- |
| 10 (ADM_CUST_TOPOLOGY) | **0 = ADM_CUSTOM_TOP_CAL** | 28 | 4 |
| 11 (ADM_AUDPROC) | 1 = ADM_AUDPROC_CAL | 30 | 5 |
| 12 (ADM_AUDVOL) | 3 = ADM_AUDVOL_CAL | 40 | 7 |
| **39 (CORE_CUSTOM_TOPOLOGIES)** | **1 = ADM_AUDPROC_CAL** | 48 | 2 |
| 13..27, 29, 31..38, 41..47 | 1 = ADM_AUDPROC_CAL | 49, 50 | 8, 9 |

So the 5556-byte type-39 container the HAL sends is routed to the **audproc
parameter** slot, not to the custom-topology slot. Only cal type 10 reaches
`ADM_CUSTOM_TOP_CAL`.

## Evidence 2 - stock never builds ADM_CMD_ADD_TOPOLOGIES

Scanned every `.ko` in `_ref/official_vendor/lib/modules` for the
`movz/movk` immediate pair of each topology opcode:

| opcode | stock module | site |
| --- | --- | --- |
| ADM_CMD_ADD_TOPOLOGIES 0x10335 | **none** | - |
| ASM_CMD_ADD_TOPOLOGIES 0x10dbe | `audio_q6.ko` | `send_asm_custom_topology` |
| AFE_CMD_ADD_TOPOLOGIES 0x100f8 | `audio_q6.ko` | `afe_send_custom_topology` |

`audio_q6.ko` also exports `adm_send_calibration`, `adm_set_cal` etc., but no
other stock module calls them for cal type 10 (checked relocation tables of
all modules). In the 4.19 reference source, `send_adm_custom_topology()` sends
the raw `ADM_CUSTOM_TOP_CAL` block unchanged (no filtering, no count prefix,
payload_addr + mem_map_handle + size), and is only called from `adm_open()`.

## Evidence 3 - the live HAL never SETs cal type 10

The HyperOS HAL running on the tablet sends calibration through
`/dev/msm_audio_cal`; the 6.18 `q6cal` driver logs every ioctl. In the saved
boot logs (`out/p618-082/kmsg-087.log`, `kmsg-089.log`) cal type 10 appears
only as an ALLOCATE (`cmd=200 size=16 cal_size=0`). The only large custom
block is `cmd=203 cal_type=39 ... cal_size=5556`. With Evidence 1, that block
lands in `ADM_AUDPROC_CAL`, and `ADM_CUSTOM_TOP_CAL` stays empty, so
`send_adm_custom_topology()` has nothing to send even on stock.

## Evidence 4 - independent ACDB parse agrees

`Forte_Global_cal.acdb` container format (verified by walking the file):

- 16-byte header: `"QCMSNDDB"` + u32 0 + u32 0.
- 12-byte `GCDB` section header: `"GCDB"` + u32 0 + u32 0xa584 + u32 0xa584.
  The TLV area starts at 0x20 and 0x20 + 0xa584 == file size (42404).
- Then packed TLVs, no padding: `{char tag[8]; u32 len; u8 data[len]}`:
  `MODIFIED`, `SWPNAME `, `SWPVERS `, `OEMINFO `, `GPROPLUT`, `GLBLLUT `,
  `ADSPVERS`, `CDCNAME `, `MINFOLUT`, `DATAPOOL` (0x9da4 bytes at 0x24a),
  `ACSWVER2`, `ASTILUT0`, `ASTICDFT`, `ASTICDOT`, `VS2ILUT0`, `VS2ICDFT`,
  `VS2ICDOT`, `SWPNAME2`.
- `DATAPOOL` is 34 length-prefixed blobs `{u32 len; data[len]}` that consume
  it exactly. Blob index 0x87ec is 0x15b4 bytes and is **byte-identical** to
  the type-39 container the HAL sends (`common_custom_topo.bin`, sha256
  `1763dd231ac4e8bbd3643cf09d869ffe558a3b16b5c03d8326187e1ed25dbcc8`).
- `GPROPLUT` is `{u32 count; {u32 param_id, u32 pool_offset} * count}` and
  maps param 0x131a7 -> blob 0x7e38 and 0x132ac -> blob 0x87ec; other LUTs
  (`GLBLLUT`, `VS2ILUT0`, ...) use different key spaces.

Extraction (python):

```python
d = open(r"_ref\official_vendor\etc\acdbdata\Forte\Forte_Global_cal.acdb", "rb").read()
off = 0x20
while off + 12 <= len(d):
    tag = d[off:off+8]; ln = int.from_bytes(d[off+8:off+12], "little")
    if tag == b"DATAPOOL":
        pool, pool_len = off + 12, ln
    off += 12 + ln
blobs, p = {}, 0                 # blob index == offset of its length word in DATAPOOL
while p < pool_len:
    ln = int.from_bytes(d[pool+p:pool+p+4], "little")
    blobs[p] = d[pool+p+4:pool+p+4+ln]
    p += 4 + ln
blob = blobs[0x87ec]             # == common_custom_topo.bin (sha256 1763dd23...)
```

## Evidence 5 - the ADSP firmware already knows the MiSound topology

Scanning the ADM's topology registry region in `adsp.b11`
(0xb0200000 base, file range 0x674000..0x677000, u32 values 0x10000000..
0x10040000) gives 64 unique topology/module ids including `0x1000a000`,
`0x1000a100`, `0x1000a101`, `0x1000a106`. Not present: `0x100108db` (a module
listed in the type-39 record for 0x1000a100), `0x10010315`, `0x1002a000`.

## Evidence 6 - the COPP topology is resolved per port/copp in stock (P618-103)

`audio_q6.ko` keeps a real per-port topology table:

- `adm_get_topology_for_port_copp_idx(port_id, copp_idx)` validates the port
  (`adm_validate_and_get_port_index`) and returns
  `adm_copp_topology[port][copp_idx]` - an 8-entry u32 array per port, in
  `.bss` (section-relative offset 0x3fa8, stride 32 bytes).
- `adm_get_topology_for_port_from_copp_id(port_id, copp_id)` resolves a DSP
  copp id (slots at +8..+0x24 of the same per-port struct) back to the
  topology id.
- On the AFE side, `afe_send_port_topology_id(port_id)` reads a topology id
  from calibration (`afe_get_cal_topology_id(port, &topo, 8)`, retried with
  index 9 for some ports), sends `AFE_CMD_ADD_TOPOLOGIES` for the port when
  it is nonzero, and stores the id in a per-port array.

Our 6.18 port has none of this: `q6afe.c` has no topology code and
`q6routing.c:393` opens every COPP with `NULL_COPP_TOPOLOGY` (0x10312).
A DAP module parameter can only apply to a COPP whose topology contains
that module, so with a null COPP topology the MiSound/DAP params can never
take effect - consistent with P618-095/098 (toggles silent) and with the
ADM answering `ADSP_ENEEDMORE` for the DAP records in band (P618-103).

INFERRED: this table is what the removed P618-092 "cal-topology
substitution" was approximating; the substitution in `q6adm` was the wrong
place, but the effect (open the COPP with the MiSound topology) matches
stock. Open questions: the exact record grammar of the 5556-byte type-39
container (u32 count 102 followed by variable entries mixing
topology/module ids) and which cal type feeds `afe_get_cal_topology_id`
indices 8/9 - both need firmware/libacdbloader analysis.

## Conclusions

1. There is no "real type-10 payload" to recover: this HAL never delivers one,
   and the stock ADM never sends `ADD_TOPOLOGIES`. P618-089's "parked until a
   type-10 payload exists" is resolved - it cannot exist on this ROM.
2. The type-39 container is ADM **audproc calibration** (cal index 1). It must
   go through the PP-params path (`ADM_CMD_SET_PP_PARAMS_V5`, opcode 0x10328),
   not through `ADD_TOPOLOGIES`.
3. The MiSound topology is preloaded in the ADSP registry, so
   `ADM_CMD_DEVICE_OPEN_V8` with 0x1000a100 should be accepted once the port
   does not disturb the ADM first. The port's cal-topology substitution
   (0x10312 -> 0x1000a100) is also not stock behavior and should be dropped.
4. Port cleanup: remove `adm_add_custom_topologies()` and the cal-topology
   substitution; register type 39 as a plain audproc cal. Then the ADM sees
   exactly the stock sequence.
