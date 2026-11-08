// Thief PPC: x:\prj\tech\libsrc\lgalloc\poolimp.cpp.

#include "poolimp.h"

// The original reserves 64 MB of address space (VirtualAlloc MEM_RESERVE)
// and commits it 64 KB at a time as the stack of pool memory grows. The
// port takes 64 KB chunks from the platform instead; the tail of a chunk
// that cannot hold the next request is left unused.
#define POOL_CORE_CHUNK 0x10000

static char *s_pCoreStack;      // Dromed.exe 0x00A7C120
static char *s_pCoreStackLimit; // gm_pCoreStackLimit

cPoolAllocator *cPoolAllocator::m_pPools;

// Dromed.exe 0x0066CF10
void *cPoolCore::Alloc(uint size)
{
    char *block;

    if (size & 3)
        size += 4 - (size & 3);
    if (s_pCoreStack == NULL || s_pCoreStack + size > s_pCoreStackLimit) {
        uint chunk = size > POOL_CORE_CHUNK ? size : POOL_CORE_CHUNK;

        s_pCoreStack = (char *)ThiefSysAlloc(chunk);
        if (s_pCoreStack == NULL) {
            s_pCoreStackLimit = NULL;
            CriticalMsg("VirtualAlloc failed!", __FILE__, 0x56);
            return NULL;
        }
        s_pCoreStackLimit = s_pCoreStack + chunk;
    }
    block = s_pCoreStack;
    s_pCoreStack += size;
    return block;
}

// Dromed.exe 0x0066CFF0
void cPoolAllocator::Init(uint elementSize)
{
    m_pFreeList = NULL;
    m_nElementSize = elementSize < 4 ? 4 : elementSize;
    m_nBlockElements = 0x800 / m_nElementSize;
    if (m_nBlockElements == 0)
        m_nBlockElements = 1;
    m_pNextPool = m_pPools;
    m_pPools = this;
}

// Dromed.exe 0x0066D040: a new block of elements, each linked to the next.
void cPoolAllocator::ThreadNewBlock()
{
    char *block, *element;

    if (m_pFreeList != NULL)
        CriticalMsg("ThreadNew called when not empty", __FILE__, 0xC4);
    block = (char *)cPoolCore::Alloc(m_nElementSize * m_nBlockElements);
    m_pFreeList = block;
    if (block == NULL)
        return;
    element = block + (m_nBlockElements - 1) * m_nElementSize;
    *(void **)element = NULL;
    while (element != block) {
        char *previous = element - m_nElementSize;

        *(void **)previous = element;
        element = previous;
    }
}

// Dromed.exe 0x0066D0A0
void *cPoolAllocator::Alloc()
{
    void *element = m_pFreeList;

    if (element == NULL) {
        ThreadNewBlock();
        element = m_pFreeList;
        if (element == NULL)
            return NULL;
    }
    m_pFreeList = *(void **)element;
    return element;
}

// Dromed.exe 0x0066D0C0
void cPoolAllocator::Free(void *element)
{
    *(void **)element = m_pFreeList;
    m_pFreeList = element;
}
