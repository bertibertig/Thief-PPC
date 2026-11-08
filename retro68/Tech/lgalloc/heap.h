// Thief PPC: x:\prj\tech\libsrc\lgalloc\heap: a first-fit heap on large
// core blocks (136 KB and up) from the allocator below. Every block has a
// 16-byte header; free blocks are on a doubly linked list that starts and
// ends at the sentinel block inside cHeap; a core block ends in a size-0
// marker.
#ifndef HEAP_H
#define HEAP_H

#include "membase.h"

#define HEAPBLOCK_FREE 0x2D3F98A1
#define HEAPBLOCK_USED 0x98A12D3F

class cHeapBlock {
public:
    enum eMergeResult { kMerged, kNeighbourUsed, kNoNeighbour };
    enum eClaimResult { kKeptWhole, kSplit };

    eMergeResult MergeBackward();
    eMergeResult MergeForward();
    eClaimResult Reclaim(uint size, cHeapBlock &listHead);

    cHeapBlock *Next() { return (cHeapBlock *)((char *)this + m_nSize); }
    // The block is a whole core block (first block, followed by the end).
    int IsWholeCore() { return m_pPrevious == NULL && Next()->m_nSize == 0; }
    void Unlink()
    {
        m_pNextFree->m_pPrevFree = m_pPrevFree;
        m_pPrevFree->m_pNextFree = m_pNextFree;
    }
    // Put the block on the free list right after listHead.
    void LinkAfter(cHeapBlock *listHead)
    {
        m_pPrevFree = listHead;
        m_pNextFree = listHead->m_pNextFree;
        listHead->m_pNextFree = this;
        m_pNextFree->m_pPrevFree = this;
    }

    uint m_nSize;               // +0x00 with header, 0 at a core's end
    cHeapBlock *m_pPrevious;    // +0x04 the block before in memory
    ulong m_nMagic;             // +0x08 HEAPBLOCK_FREE / _USED
    ulong m_nPad;               // +0x0C
    cHeapBlock *m_pPrevFree;    // +0x10 (only while free)
    cHeapBlock *m_pNextFree;    // +0x14
};

class cHeap : public cMallocBase {
public:
    cHeap();
    ~cHeap();

    void *Alloc(ulong size);
    void *Realloc(void *block, ulong size);
    void Free(void *block);
    void HeapMinimize();
    ulong GetSize(void *block);
    long VerifyHeap();

private:
    cHeapBlock *MoreCore(uint size);
    int DoMinimize();

    cHeapBlock m_FreeList;  // +0x08 sentinel (size 0, never used)
    uint m_nFreeCores;      // +0x28 whole core blocks on the free list
};

#endif
