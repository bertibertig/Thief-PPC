// Thief PPC: x:\prj\tech\libsrc\lgalloc\stdalloc: the bottom of the chain,
// a Win32 private heap in the original, the Memory Manager's application
// heap in the port (ThiefSysAlloc).
#ifndef STDALLOC_H
#define STDALLOC_H

#include "membase.h"

class cStdAlloc : public cMallocBase {
public:
    cStdAlloc() : m_hHeap(NULL) {}

    void Init();
    void *Alloc(ulong size);
    void *Realloc(void *block, ulong size);
    void Free(void *block);
    ulong GetSize(void *block);
    void HeapMinimize();
    long VerifyHeap();

private:
    void *m_hHeap;  // +0x08 HeapCreate handle (unused by the port)
};

#endif
