// Thief PPC: x:\prj\tech\libsrc\lgalloc\memcore.cpp: the allocator chain.
//
// The original reads the chain from lg.ini [Allocator] (UseExternal,
// Heap, MultiPool, Timings, Debug). The shipped lg.ini has no such
// section, and reading it would allocate before the allocator exists, so
// the port builds the default chain: cPrimaryMalloc -> cMultiPool ->
// cHeap -> cStdAlloc. cMemAllocTimer and cHeapDebug (off by default) are
// not reconstructed.

#include <new>

#include "heap.h"
#include "multpool.h"
#include "primallc.h"
#include "stdalloc.h"

IDebugMalloc *g_pMalloc;
sAllocLimits *g_pAllocLimits;

// The allocators live in static storage (Dromed.exe 0x009FE5D0 ..
// 0x00A7C0E8) and are constructed here, before anything else allocates.
static union { char bytes[sizeof(cStdAlloc)]; double align; } s_StdAlloc;
static union { char bytes[sizeof(cHeap)]; double align; } s_Heap;
static union { char bytes[sizeof(cMultiPool)]; double align; } s_MultiPool;
static union { char bytes[sizeof(cPrimaryMalloc)]; double align; } s_PrimaryMalloc;

static cPrimaryMalloc *Primary()
{
    return (cPrimaryMalloc *)s_PrimaryMalloc.bytes;
}

// Dromed.exe 0x0066A470
int HeapInit()
{
    cStdAlloc *stdAlloc;
    cHeap *heap;
    cMultiPool *multiPool;
    cPrimaryMalloc *primary;

    if (g_pMalloc != NULL)
        return 1;
    stdAlloc = new (s_StdAlloc.bytes) cStdAlloc;
    heap = new (s_Heap.bytes) cHeap;
    multiPool = new (s_MultiPool.bytes) cMultiPool;
    primary = new (s_PrimaryMalloc.bytes) cPrimaryMalloc;
    stdAlloc->Init();
    heap->SetNext(stdAlloc);
    multiPool->SetNext(heap);
    multiPool->Init();
    primary->SetNext(multiPool);
    g_pAllocLimits = &primary->m_Limits;
    g_pMalloc = primary;
    return 1;
}

// Dromed.exe 0x0066A6B0 (the original first asks LGAllocOverride whether
// the CRT allocator is replaced; in the port it always is).
int AllocSetPageFunc(tAllocPageFunc func)
{
    Primary()->m_pfnPageFunc = func;
    return 1;
}

// Dromed.exe 0x0066A6D0
void AllocGetLimits(sAllocLimits *limits)
{
    *limits = Primary()->m_Limits;
}

// Dromed.exe 0x0066A700
ulong AllocSetAllocCap(ulong cap)
{
    ulong old = Primary()->m_Limits.allocCap;

    Primary()->m_Limits.allocCap = cap;
    Primary()->m_Limits.initAllocCap = cap;
    return old;
}
