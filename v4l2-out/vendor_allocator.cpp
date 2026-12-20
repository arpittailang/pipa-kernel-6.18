#include <C2AllocatorGralloc.h>
#include <C2AllocatorIon.h>
#include <cstdio>

// C2Allocator::ION == 0x10 (the runtime log confirms input linear pools
// request 0x10); every other id keeps today's gralloc fallback. The enum
// header is not part of the vendor-visible include set.
extern "C" C2Allocator* CreateAllocator(C2Allocator::id_t allocatorId) {
    if (FILE* f = fopen("/data/local/tmp/shim.log", "a")) {
        fprintf(f, "CreateAllocator(%u)\n", allocatorId);
        fclose(f);
    }
    if (allocatorId == 0x10) {
        return new android::C2AllocatorIon(allocatorId);
    }
    return new android::C2AllocatorGralloc(allocatorId, true);
}

extern "C" C2BlockPool* CreateBlockPool(C2Allocator::id_t allocatorId,
                                       C2BlockPool::local_id_t poolId) {
    (void)allocatorId;
    (void)poolId;
    return nullptr;
}
