// Thief PPC: x:\prj\tech\libsrc\lgalloc\heap.cpp.

#include "heap.h"

#define HEAP_CORE_MIN 0x22000

// A request as a block size: 1/16 slack below 32 KB (room to grow in
// place), the header, rounded to 16 bytes, at least 32.
static uint BlockSizeFor(ulong size)
{
    if (size < 0x8000)
        size += size >> 4;
    if (size + 0x10 <= 0x20)
        return 0x20;
    return (uint)((size + 0xF) & ~0xFUL) + 0x10;
}

// Dromed.exe 0x0066CA50: join the free block before this one in memory
// (which stays on the free list where it is).
cHeapBlock::eMergeResult cHeapBlock::MergeBackward()
{
    cHeapBlock *previous = m_pPrevious;

    if (previous == NULL)
        return kNoNeighbour;
    if (previous->m_nMagic == HEAPBLOCK_USED)
        return kNeighbourUsed;
    previous->m_nSize += m_nSize;
    if (Next()->m_nSize != 0)
        Next()->m_pPrevious = previous;
    return kMerged;
}

// Dromed.exe 0x0066CA90: take the free block after this one off the free
// list and into this one.
cHeapBlock::eMergeResult cHeapBlock::MergeForward()
{
    cHeapBlock *next = Next();

    if (next->m_nSize == 0)
        return kNoNeighbour;
    if (next->m_nMagic == HEAPBLOCK_USED)
        return kNeighbourUsed;
    next->Unlink();
    m_nSize += next->m_nSize;
    if (Next()->m_nSize != 0)
        Next()->m_pPrevious = this;
    return kMerged;
}

// Dromed.exe 0x0066CAF0: cut the block to size when more than 1 KB is
// left; the rest goes on the free list after listHead.
cHeapBlock::eClaimResult cHeapBlock::Reclaim(uint size, cHeapBlock &listHead)
{
    cHeapBlock *rest;

    if (m_nSize - size <= 0x400)
        return kKeptWhole;
    rest = (cHeapBlock *)((char *)this + size);
    rest->m_nSize = m_nSize - size;
    m_nSize = size;
    rest->m_nMagic = HEAPBLOCK_FREE;
    rest->LinkAfter(&listHead);
    rest->m_pPrevious = this;
    if (rest->Next()->m_nSize != 0)
        rest->Next()->m_pPrevious = rest;
    return kSplit;
}

// Dromed.exe 0x0066CB60
cHeap::cHeap() : m_nFreeCores(0)
{
    m_FreeList.m_nSize = 0;
    m_FreeList.m_pPrevious = NULL;
    m_FreeList.m_nMagic = HEAPBLOCK_FREE;
    m_FreeList.m_pPrevFree = &m_FreeList;
    m_FreeList.m_pNextFree = &m_FreeList;
}

// Dromed.exe 0x0066CB90
cHeap::~cHeap()
{
}

// Dromed.exe 0x0066CBA0: first fit along the free list.
void *cHeap::Alloc(ulong size)
{
    uint blockSize = BlockSizeFor(size);
    cHeapBlock *block = m_FreeList.m_pNextFree;
    cHeapBlock *listHead;

    while (block->m_nSize < blockSize) {
        if (block == &m_FreeList) {
            block = MoreCore(blockSize);
            if (block == NULL) {
                if (DoMinimize())
                    block = MoreCore(blockSize);
                if (block == NULL)
                    return NULL;
            }
            break;
        }
        block = block->m_pNextFree;
    }
    if (block->IsWholeCore())
        --m_nFreeCores;
    listHead = block->m_pPrevFree;
    block->Unlink();
    block->m_nMagic = HEAPBLOCK_USED;
    block->Reclaim(blockSize, *listHead);
    return (char *)block + 0x10;
}

// Dromed.exe 0x0066CC60. Shrinking keeps the block; growing first tries
// the free neighbour after it.
void *cHeap::Realloc(void *data, ulong size)
{
    cHeapBlock *block;
    uint room;
    void *moved;

    if (data == NULL)
        return Alloc(size);
    block = (cHeapBlock *)((char *)data - 0x10);
    room = block->m_nSize - 0x10;
    if (size <= room)
        return data;
    {
        uint blockSize = BlockSizeFor(size);

        if (block->MergeForward() == cHeapBlock::kMerged && blockSize <= block->m_nSize) {
            block->Reclaim(blockSize, m_FreeList);
            return data;
        }
    }
    moved = Alloc(size);
    if (moved != NULL)
        memcpy(moved, data, room);
    // As in the original the old block is freed even when Alloc failed.
    Free(data);
    return moved;
}

// Dromed.exe 0x0066CD30: a new core block of at least 136 KB, first on
// the free list.
cHeapBlock *cHeap::MoreCore(uint size)
{
    uint coreSize = size + 4;
    cHeapBlock *block;

    if (coreSize < HEAP_CORE_MIN)
        coreSize = HEAP_CORE_MIN;
    else
        coreSize += 0x1000 - (coreSize & 0xFFF);
    block = (cHeapBlock *)m_pNext->Alloc(coreSize + 4);
    if (block == NULL)
        return NULL;
    ((cHeapBlock *)((char *)block + coreSize - 4))->m_nSize = 0;
    block->m_pPrevious = NULL;
    block->m_nSize = coreSize - 4;
    block->m_nMagic = HEAPBLOCK_FREE;
    block->LinkAfter(&m_FreeList);
    ++m_nFreeCores;
    return block;
}

// Dromed.exe 0x0066CDB0. A whole core block goes back below while another
// one is free; else it waits at the end of the free list.
void cHeap::Free(void *data)
{
    cHeapBlock *block, *previous;
    int wholeCore;

    if (data == NULL)
        return;
    block = (cHeapBlock *)((char *)data - 0x10);
    block->MergeForward();
    previous = block->m_pPrevious;
    if (block->MergeBackward() == cHeapBlock::kMerged) {
        previous->Unlink();
        block = previous;
    }
    wholeCore = block->IsWholeCore();
    if (wholeCore && m_nFreeCores > 1) {
        m_pNext->Free(block);
        return;
    }
    block->m_nMagic = HEAPBLOCK_FREE;
    if (!wholeCore) {
        block->LinkAfter(&m_FreeList);
        return;
    }
    block->LinkAfter(m_FreeList.m_pPrevFree);
    ++m_nFreeCores;
}

// Dromed.exe 0x0066CE70: give every free whole core block back. (The
// original does not count them off m_nFreeCores; kept.)
int cHeap::DoMinimize()
{
    cHeapBlock *block = m_FreeList.m_pNextFree;
    int freed = 0;

    do {
        cHeapBlock *next = block->m_pNextFree;

        if (block->m_nSize != 0 && block->IsWholeCore()) {
            block->Unlink();
            m_pNext->Free(block);
            freed = 1;
        }
        block = next;
    } while (block != &m_FreeList);
    m_pNext->HeapMinimize();
    return freed;
}

// Dromed.exe 0x0066CED0
void cHeap::HeapMinimize()
{
    DoMinimize();
}

// Dromed.exe 0x0066CEE0
ulong cHeap::GetSize(void *data)
{
    if (data == NULL)
        return 0xFFFFFFFF;
    return ((cHeapBlock *)((char *)data - 0x10))->m_nSize - 0x10;
}

// Dromed.exe 0x0066CF00
long cHeap::VerifyHeap()
{
    return 0;
}
