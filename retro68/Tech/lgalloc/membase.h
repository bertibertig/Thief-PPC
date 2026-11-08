// Thief PPC: x:\prj\tech\libsrc\lgalloc\membase: the base of the
// allocators in the chain: m_pNext is the allocator below, the debug
// methods default to plain calls.
#ifndef MEMBASE_H
#define MEMBASE_H

#include "allocapi.h"

class cMallocBase : public IDebugMalloc {
public:
    cMallocBase() : m_pNext(NULL) {}

    long QueryInterface(const void *iid, void **object);
    ulong AddRef();
    ulong Release();
    int DidAlloc(void *block);
    void HeapMinimize();
    void *AllocEx(ulong size, const char *file, int line);
    void *ReallocEx(void *block, ulong size, const char *file, int line);
    void FreeEx(void *block, const char *file, int line);
    long VerifyAlloc(void *block);
    long VerifyHeap();
    void DumpHeapInfo();
    void DumpStats();
    void DumpBlocks();
    void DumpModules();
    void PushCredit(const char *file, int line);
    void PopCredit();

    void SetNext(IDebugMalloc *next) { m_pNext = next; }

protected:
    IDebugMalloc *m_pNext;  // +0x04
};

#endif
