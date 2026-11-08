// Thief PPC: x:\prj\tech\libsrc\lgalloc\primallc.cpp.
//
// The original guards every call with a spin lock on the thread id
// (g_AllocMutex). The port has no preemptive threads; the Mac's interrupt
// time code (Sound Manager, Time Manager) never allocates.

#include "primallc.h"

// Dromed.exe 0x0066AD70
cPrimaryMalloc::cPrimaryMalloc() : m_pfnPageFunc(NULL)
{
    m_Limits.totalAlloc = 0;
    m_Limits.allocCap = 0x2000000;
    m_Limits.initAllocCap = 0x2000000;
    m_Limits.peakAlloc = 0;
}

// Dromed.exe 0x0066AD90
void *cPrimaryMalloc::Alloc(ulong size)
{
    int paged = 0;
    void *block;

    if (size == 0)
        size = 1;
    for (;;) {
        if (m_Limits.totalAlloc > m_Limits.allocCap && m_pfnPageFunc != NULL)
            paged = m_pfnPageFunc(size, &m_Limits) != 0;
        block = m_pNext->Alloc(size);
        if (block != NULL)
            break;
        if (!paged) {
            CriticalMsg("Out of memory", __FILE__, 0x60);
            return NULL;
        }
    }
    m_Limits.totalAlloc += m_pNext->GetSize(block);
    if (m_Limits.totalAlloc > m_Limits.peakAlloc)
        m_Limits.peakAlloc = m_Limits.totalAlloc;
    return block;
}

// Dromed.exe 0x0066AEB0
void *cPrimaryMalloc::Realloc(void *block, ulong size)
{
    ulong old;
    int paged = 0;
    void *moved;

    if (block == NULL)
        return Alloc(size);
    if (size == 0) {
        Free(block);
        return NULL;
    }
    old = m_pNext->GetSize(block);
    for (;;) {
        if ((long)(size - old) > 0 && m_pfnPageFunc != NULL && m_Limits.totalAlloc > m_Limits.allocCap)
            paged = m_pfnPageFunc(size - old, &m_Limits) != 0;
        moved = m_pNext->Realloc(block, size);
        if (moved != NULL)
            break;
        if (!paged) {
            CriticalMsg("Out of memory", __FILE__, 0x95);
            return NULL;
        }
    }
    m_Limits.totalAlloc += m_pNext->GetSize(moved) - old;
    if (m_Limits.totalAlloc > m_Limits.peakAlloc)
        m_Limits.peakAlloc = m_Limits.totalAlloc;
    return moved;
}

// Dromed.exe 0x0066B040
void cPrimaryMalloc::Free(void *block)
{
    if (block == NULL)
        return;
    m_Limits.totalAlloc -= m_pNext->GetSize(block);
    m_pNext->Free(block);
}

// Dromed.exe 0x0066B0C0
ulong cPrimaryMalloc::GetSize(void *block)
{
    if (block == NULL)
        return 0;
    return m_pNext->GetSize(block);
}

// Dromed.exe 0x0066B140
int cPrimaryMalloc::DidAlloc(void *block)
{
    return m_pNext->DidAlloc(block);
}

// Dromed.exe 0x0066B1B0
void cPrimaryMalloc::HeapMinimize()
{
    m_pNext->HeapMinimize();
}

// Dromed.exe 0x0066B220
void *cPrimaryMalloc::AllocEx(ulong size, const char *file, int line)
{
    int paged = 0;
    void *block;

    if (size == 0)
        size = 1;
    for (;;) {
        if (m_Limits.totalAlloc > m_Limits.allocCap && m_pfnPageFunc != NULL)
            paged = m_pfnPageFunc(size, &m_Limits) != 0;
        block = m_pNext->AllocEx(size, file, line);
        if (block != NULL)
            break;
        if (!paged) {
            CriticalMsg("Out of memory", __FILE__, __LINE__);
            return NULL;
        }
    }
    m_Limits.totalAlloc += m_pNext->GetSize(block);
    if (m_Limits.totalAlloc > m_Limits.peakAlloc)
        m_Limits.peakAlloc = m_Limits.totalAlloc;
    return block;
}

// Dromed.exe 0x0066B340
void *cPrimaryMalloc::ReallocEx(void *block, ulong size, const char *file, int line)
{
    ulong old;
    int paged = 0;
    void *moved;

    if (block == NULL)
        return AllocEx(size, file, line);
    if (size == 0) {
        FreeEx(block, file, line);
        return NULL;
    }
    old = m_pNext->GetSize(block);
    for (;;) {
        if ((long)(size - old) > 0 && m_pfnPageFunc != NULL && m_Limits.totalAlloc > m_Limits.allocCap)
            paged = m_pfnPageFunc(size - old, &m_Limits) != 0;
        moved = m_pNext->ReallocEx(block, size, file, line);
        if (moved != NULL)
            break;
        if (!paged) {
            CriticalMsg("Out of memory", __FILE__, 0x132);
            return NULL;
        }
    }
    m_Limits.totalAlloc += m_pNext->GetSize(moved) - old;
    if (m_Limits.totalAlloc > m_Limits.peakAlloc)
        m_Limits.peakAlloc = m_Limits.totalAlloc;
    return moved;
}

// Dromed.exe 0x0066B4E0
void cPrimaryMalloc::FreeEx(void *block, const char *file, int line)
{
    if (block == NULL)
        return;
    m_Limits.totalAlloc -= m_pNext->GetSize(block);
    m_pNext->FreeEx(block, file, line);
}

// Dromed.exe 0x0066B570
long cPrimaryMalloc::VerifyAlloc(void *block)
{
    return m_pNext->VerifyAlloc(block);
}

// Dromed.exe 0x0066B5F0
long cPrimaryMalloc::VerifyHeap()
{
    return m_pNext->VerifyHeap();
}
