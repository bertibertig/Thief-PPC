// Thief PPC: x:\prj\tech\libsrc\lgalloc\primallc: the top of the chain
// (g_pMalloc): counts the bytes in use against the cap and asks the page
// function to free memory above it.
#ifndef PRIMALLC_H
#define PRIMALLC_H

#include "membase.h"

class cPrimaryMalloc : public cMallocBase {
public:
    cPrimaryMalloc();

    void *Alloc(ulong size);
    void *Realloc(void *block, ulong size);
    void Free(void *block);
    ulong GetSize(void *block);
    int DidAlloc(void *block);
    void HeapMinimize();
    void *AllocEx(ulong size, const char *file, int line);
    void *ReallocEx(void *block, ulong size, const char *file, int line);
    void FreeEx(void *block, const char *file, int line);
    long VerifyAlloc(void *block);
    long VerifyHeap();

    sAllocLimits m_Limits;          // +0x08
    tAllocPageFunc m_pfnPageFunc;   // +0x18
};

#endif
