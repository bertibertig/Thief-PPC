// Thief PPC: x:\prj\tech\libsrc\lgalloc\multpool.cpp.

#include "multpool.h"

// Dromed.exe 0x0066A7B0: one pool per 4 bytes up to 64, then each pool
// covers 8, 16, 32, 64 and 128 bytes. A pool's elements hold the 4-byte
// size header and the largest request of its range.
void cMultiPool::Init()
{
    static const struct {
        int last;   // the last table entry of the range (1-based)
        int step;   // entries per pool
    } ranges[] = {{0x10, 1}, {0x20, 2}, {0x40, 4}, {0x80, 8}, {0xC0, 16}, {0x100, 32}};
    cPoolAllocator *pool = NULL;
    uint covered = 0;
    int entry = 1;
    uint range;

    m_ppPools = (cPoolAllocator **)m_pNext->Alloc(0x400);
    for (range = 0; range < sizeof(ranges) / sizeof(ranges[0]); ++range) {
        for (; entry <= ranges[range].last; ++entry) {
            if (ranges[range].step == 1 || entry % ranges[range].step == 1) {
                covered += (uint)ranges[range].step * 4;
                pool = (cPoolAllocator *)m_pNext->Alloc(sizeof(cPoolAllocator));
                if (pool != NULL)
                    pool->Init(covered + 4);
            }
            m_ppPools[entry - 1] = pool;
        }
    }
    if (entry != 0x101)
        CriticalMsg("Max multipool size is 1k", __FILE__, 0x20D);
}

// Dromed.exe 0x0066AA70
void *cMultiPool::Alloc(ulong size)
{
    ulong *block;

    if (size <= MULTIPOOL_MAX)
        block = (ulong *)PoolFor(size)->Alloc();
    else
        block = (ulong *)m_pNext->Alloc(size + 4);
    if (block == NULL)
        return NULL;
    *block = size;
    return block + 1;
}

// Dromed.exe 0x0066AAC0. A block only grows; a pool block is reused while
// its element has room.
void *cMultiPool::Realloc(void *block, ulong size)
{
    ulong *header = (ulong *)block - 1;
    ulong old = *header;

    if (size <= old)
        return block;
    if (old <= MULTIPOOL_MAX) {
        ulong room = PoolFor(old)->GetElementSize() - 4;
        ulong *moved;

        if (size <= room) {
            *header = size;
            return block;
        }
        if (size <= MULTIPOOL_MAX)
            moved = (ulong *)PoolFor(size)->Alloc();
        else
            moved = (ulong *)m_pNext->Alloc(size + 4);
        if (moved == NULL)
            return NULL;
        *moved = size;
        memcpy(moved + 1, block, room);
        PoolFor(old)->Free(header);
        return moved + 1;
    }
    header = (ulong *)m_pNext->Realloc(header, size + 4);
    if (header == NULL)
        return NULL;
    *header = size;
    return header + 1;
}

// Dromed.exe 0x0066ABC0
void cMultiPool::Free(void *block)
{
    ulong *header = (ulong *)block - 1;

    if (*header <= MULTIPOOL_MAX)
        PoolFor(*header)->Free(header);
    else
        m_pNext->Free(header);
}

// Dromed.exe 0x0066AC00
ulong cMultiPool::GetSize(void *block)
{
    ulong *header = (ulong *)block - 1;

    if (*header > MULTIPOOL_MAX)
        return m_pNext->GetSize(header) - 4;
    return PoolFor(*header)->GetElementSize() - 4;
}
