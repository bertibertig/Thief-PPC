// Thief PPC: x:\prj\tech\libsrc\lgalloc\stdalloc.cpp. HeapAlloc and its
// relatives become the platform's raw blocks (NewPtr on the Mac); only the
// core blocks of cHeap and the pool chunks come here, so their number
// stays small.

#include "stdalloc.h"

// Dromed.exe 0x0066AC60: HeapCreate(HEAP_NO_SERIALIZE, 256 KB, growable).
void cStdAlloc::Init()
{
    m_hHeap = NULL;
}

// Dromed.exe 0x0066AC80
void *cStdAlloc::Alloc(ulong size)
{
    return ThiefSysAlloc(size);
}

// Dromed.exe 0x0066ACA0
void *cStdAlloc::Realloc(void *block, ulong size)
{
    return ThiefSysRealloc(block, size);
}

// Dromed.exe 0x0066ACC0
void cStdAlloc::Free(void *block)
{
    ThiefSysFree(block);
}

// Dromed.exe 0x0066ACE0
ulong cStdAlloc::GetSize(void *block)
{
    return ThiefSysSize(block);
}

// Dromed.exe 0x0066AD00: HeapCompact.
void cStdAlloc::HeapMinimize()
{
}

// Dromed.exe 0x0066AD20: HeapValidate, S_OK or E_FAIL.
long cStdAlloc::VerifyHeap()
{
    return 0;
}
