# adsprpc (vendor ABI) -> fastrpc (6.18) compat layer

Goal: expose `/dev/adsprpc-smd` (+ `-secure`) so the vendor sensor stack
(sscrpcd, libadsprpc.so) works with the upstream fastrpc driver that already
talks to the same DSP firmware PD over the same RPMsg/GLINK channel.

Full source-level analysis: session subagent mapping (2026-12-17). Sources:
`sensors_src/adsprpc.c` (downstream), `sensors_src/drivers/char/adsprpc_shared.h`,
`drivers/misc/fastrpc.c` (upstream), `include/uapi/misc/fastrpc.h`.

## Key facts

- Both drivers send the same 40-byte `smq_msg`/`fastrpc_msg` over the same
  rpmsg endpoint; the DSP side does not need to change.
- The compat node MUST have its own cdev/fops: ioctl numbers collide
  (downstream INVOKE `0xC0105201` == upstream ALLOC_DMA_BUFF;
  downstream MUNMAP `0xC0105203` == upstream INVOKE).
- Downstream arg array entries are 16 B (`remote_arg {void *pv; size_t len}`),
  upstream 24 B (`fastrpc_invoke_args {ptr, length, fd, attr}`).
- Downstream `-1` fd means "no map"; upstream treats `0` and `-1` as no map.
- Attribute bit collision: downstream `NOVA=1` == upstream `SECUREMAP=1`.
  Never forward raw attrs; pass 0.
- Downstream `SETMODE SESSION` uses wire `tid` bit 30 - unsupported upstream.

## Minimal viable set for sscrpcd

| ioctl | need | translation |
| --- | --- | --- |
| GETINFO (nr 8, u32) | required | bind compat file to the channel ctx of the requested domain (rebind on switch, P618-064), return 1 (SMMU on) |
| INIT_ATTRS (nr 10) | required | flags ATTACH 0 / CREATE 1 / CREATE_STATIC 2 / ATTACH_SENSORS 3 -> `fastrpc_init_attach(fl, pd)` (pd 0/2), `fastrpc_init_create_process`, `fastrpc_init_create_static_process` |
| INVOKE family (nr 1/4/7/11) | required | read `{handle, sc, pra}` (+fds/attrs/crc ptrs), build `fastrpc_invoke_args[nscalars]` = `{ptr, length, fd, 0}`, call `fastrpc_internal_invoke(fl, false, handle, sc, args)` |
| MMAP_64 (nr 14) | data path | ADD_PAGES/LLC -> `fastrpc_req_mmap` (fill vaddrout back); ion fd -> `fastrpc_req_mem_map` |
| MUNMAP_64 (nr 15) | data path | `fastrpc_req_munmap` / `fastrpc_req_mem_unmap` |
| CONTROL (nr 12) | optional | DSPPROCESS_CLEAN -> `fastrpc_release_current_dsp_process`; KALLOC -> 1; others no-op |
| GET_DSP_INFO (nr 16) | optional | fill domain + attributes from upstream `fastrpc_get_dsp_info` where possible, else zeros |
| SETMODE (nr 5) / GETPERF (nr 9) | optional | no-op / -ENOTTY |

## Exact downstream LP64 structs

```c
struct remote_buf   { void *pv; size_t len; };            /* 16 */
struct remote_dma_handle { int fd; uint32_t offset; };     /* 8 */
union  remote_arg { struct remote_buf buf; struct remote_dma_handle dma; uint32_t h; }; /* 16 */

struct fastrpc_ioctl_invoke        { uint32_t handle; uint32_t sc; union remote_arg *pra; };
struct fastrpc_ioctl_invoke_fd     { struct fastrpc_ioctl_invoke inv; int *fds; };
struct fastrpc_ioctl_invoke_attrs  { struct fastrpc_ioctl_invoke inv; int *fds; unsigned int *attrs; };
struct fastrpc_ioctl_invoke_crc    { struct fastrpc_ioctl_invoke inv; int *fds; unsigned int *attrs; unsigned int *crc; };

struct fastrpc_ioctl_init { uint32_t flags; uintptr_t file; uint32_t filelen; int32_t filefd;
                            uintptr_t mem; uint32_t memlen; int32_t memfd; }; /* 40 */
struct fastrpc_ioctl_init_attrs { struct fastrpc_ioctl_init init; int attrs; unsigned int siglen; }; /* 48 */

struct fastrpc_ioctl_mmap_64 { int fd; uint32_t flags; uint64_t vaddrin; size_t size; uint64_t vaddrout; }; /* 32 */
struct fastrpc_ioctl_munmap_64 { uint64_t vaddrout; size_t size; };
struct fastrpc_ioctl_control { uint32_t req; union { ... } };
struct fastrpc_ioctl_dsp_capabilities { uint32_t domain; uint32_t dsp_attributes[7]; };
```

## Ioctl numeric values (LP64)

INVOKE `0xC0105201`, MMAP `0xC0205202`, MUNMAP `0xC0105203`,
INVOKE_FD `0xC0185204`, SETMODE `0xC0045205`, INIT `0xC0285206`,
INVOKE_ATTRS `0xC0205207`, GETINFO `0xC0045208`, GETPERF `0xC0185209`,
INIT_ATTRS `0xC030520A`, INVOKE_CRC `0xC028520B`, CONTROL `0xC00C520C`,
MUNMAP_FD `0xC018520D`, MMAP_64 `0xC020520E`, MUNMAP_64 `0xC010520F`,
GET_DSP_INFO `0xC0205210`.

## Pitfalls

1. Do not route invoke through `fastrpc_invoke()` (it re-reads the upstream
   UAPI struct); call `fastrpc_internal_invoke()` directly.
2. Init method 7: downstream sends 6 in-buffers (attrs/siglen separate),
   upstream 4 - firmware may count strictly.
3. `ADSP_MMAP_HEAP_ADDR`/`REMOTE_HEAP_ADDR` cannot be supported.
4. 32-bit clients use different struct sizes (compat ioctl path).
5. Early-wakeup hint u32 at the end of the invoke metadata: downstream has it,
   upstream not - tolerated by the DSP.
