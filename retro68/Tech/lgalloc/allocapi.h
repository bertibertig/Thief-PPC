// Thief PPC: x:\prj\tech\h\allocapi.h: lgalloc's allocator interface.
// Every allocator in the chain is an IDebugMalloc (IMalloc plus the debug
// methods); each forwards to the next one below it. The slots keep the
// original vtable order (Alloc 0x0C ... VerifyHeap 0x34).
#ifndef ALLOCAPI_H
#define ALLOCAPI_H

#include "lg.h"

class IDebugMalloc {
public:
    virtual long QueryInterface(const void *iid, void **object) = 0;
    virtual ulong AddRef() = 0;
    virtual ulong Release() = 0;
    virtual void *Alloc(ulong size) = 0;                      // +0x0C
    virtual void *Realloc(void *block, ulong size) = 0;       // +0x10
    virtual void Free(void *block) = 0;                       // +0x14
    virtual ulong GetSize(void *block) = 0;                   // +0x18
    virtual int DidAlloc(void *block) = 0;                    // +0x1C
    virtual void HeapMinimize() = 0;                          // +0x20
    virtual void *AllocEx(ulong size, const char *file, int line) = 0;
    virtual void *ReallocEx(void *block, ulong size, const char *file, int line) = 0;
    virtual void FreeEx(void *block, const char *file, int line) = 0;
    virtual long VerifyAlloc(void *block) = 0;
    virtual long VerifyHeap() = 0;                            // +0x34
    virtual void DumpHeapInfo() = 0;
    virtual void DumpStats() = 0;
    virtual void DumpBlocks() = 0;
    virtual void DumpModules() = 0;
    virtual void PushCredit(const char *file, int line) = 0;
    virtual void PopCredit() = 0;
};

// The bookkeeping of cPrimaryMalloc that g_pAllocLimits points at.
struct sAllocLimits {
    ulong totalAlloc;   // bytes handed out now
    ulong allocCap;     // above this the page function is asked first
    ulong initAllocCap;
    ulong peakAlloc;
};

// Called when the cap is exceeded; nonzero when it freed something and
// the allocation should be retried.
typedef int (*tAllocPageFunc)(ulong needed, sAllocLimits *limits);

extern IDebugMalloc *g_pMalloc;
extern sAllocLimits *g_pAllocLimits;

// memcore.cpp: build the allocator chain (the CRT's _heap_init calls it).
int HeapInit();
int AllocSetPageFunc(tAllocPageFunc func);
void AllocGetLimits(sAllocLimits *limits);
ulong AllocSetAllocCap(ulong cap);

#endif
