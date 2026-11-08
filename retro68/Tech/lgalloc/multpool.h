// Thief PPC: x:\prj\tech\libsrc\lgalloc\multpool: blocks up to 1 KB from
// pools by size class, larger ones from the allocator below. Each block
// starts with its requested size (4 bytes).
#ifndef MULTPOOL_H
#define MULTPOOL_H

#include "membase.h"
#include "poolimp.h"

#define MULTIPOOL_MAX 0x400

class cMultiPool : public cMallocBase {
public:
    cMultiPool() : m_ppPools(NULL) {}

    void Init();
    void *Alloc(ulong size);
    void *Realloc(void *block, ulong size);
    void Free(void *block);
    ulong GetSize(void *block);

private:
    // The pool for sizes (size - 1) / 4 * 4 + 1 .. + 4.
    cPoolAllocator *PoolFor(ulong size) { return m_ppPools[(size - 1) >> 2]; }

    cPoolAllocator **m_ppPools; // +0x08 256 entries, neighbours share pools
};

#endif
