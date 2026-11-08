// Thief PPC: x:\prj\tech\libsrc\lgalloc\poolimp: fixed-size block pools.
// cPoolCore hands out memory that is never given back; each
// cPoolAllocator threads blocks of about 2 KB into a free list of
// equal elements.
#ifndef POOLIMP_H
#define POOLIMP_H

#include "lg.h"

class cPoolCore {
public:
    static void *Alloc(uint size);
};

class cPoolAllocator {
public:
    void Init(uint elementSize);
    void *Alloc();
    void Free(void *element);
    uint GetElementSize() const { return m_nElementSize; }

private:
    void ThreadNewBlock();

    void *m_pFreeList;          // +0x00
    uint m_nElementSize;        // +0x04
    uint m_nBlockElements;      // +0x08
    cPoolAllocator *m_pNextPool; // +0x0C

    static cPoolAllocator *m_pPools;
};

#endif
