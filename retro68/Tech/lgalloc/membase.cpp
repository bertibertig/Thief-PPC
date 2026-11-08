// Thief PPC: x:\prj\tech\libsrc\lgalloc\membase.cpp.

#include "membase.h"

// Dromed.exe 0x0066D0D0. The original answers IID_IMalloc and
// IID_IDebugMalloc only; the port has no other interface to ask for.
long cMallocBase::QueryInterface(const void *, void **object)
{
    *object = this;
    AddRef();
    return 0;
}

// The allocators are static objects: no reference counting.
ulong cMallocBase::AddRef()
{
    return 1;
}

// Dromed.exe 0x0066D130
ulong cMallocBase::Release()
{
    return 1;
}

// Dromed.exe 0x0066D140
int cMallocBase::DidAlloc(void *)
{
    return -1;
}

// Dromed.exe 0x0066D150
void cMallocBase::HeapMinimize()
{
    if (m_pNext != NULL)
        m_pNext->HeapMinimize();
}

// Dromed.exe 0x0066D170
void *cMallocBase::AllocEx(ulong size, const char *, int)
{
    return Alloc(size);
}

// Dromed.exe 0x0066D190
void *cMallocBase::ReallocEx(void *block, ulong size, const char *, int)
{
    return Realloc(block, size);
}

// Dromed.exe 0x0066D1B0
void cMallocBase::FreeEx(void *block, const char *, int)
{
    Free(block);
}

// Dromed.exe 0x0066D1D0
long cMallocBase::VerifyAlloc(void *)
{
    return 0;
}

// Dromed.exe 0x0066D1E0
long cMallocBase::VerifyHeap()
{
    if (m_pNext != NULL)
        return m_pNext->VerifyHeap();
    return 0;
}

// Dromed.exe 0x0066D200 .. 0x0066D2A0: passed down the chain.
void cMallocBase::DumpHeapInfo()
{
    if (m_pNext != NULL)
        m_pNext->DumpHeapInfo();
}

void cMallocBase::DumpStats()
{
    if (m_pNext != NULL)
        m_pNext->DumpStats();
}

void cMallocBase::DumpBlocks()
{
    if (m_pNext != NULL)
        m_pNext->DumpBlocks();
}

void cMallocBase::DumpModules()
{
    if (m_pNext != NULL)
        m_pNext->DumpModules();
}

void cMallocBase::PushCredit(const char *file, int line)
{
    if (m_pNext != NULL)
        m_pNext->PushCredit(file, line);
}

void cMallocBase::PopCredit()
{
    if (m_pNext != NULL)
        m_pNext->PopCredit();
}
