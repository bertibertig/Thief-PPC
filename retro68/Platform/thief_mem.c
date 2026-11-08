/* Thief PPC: raw memory below lgalloc (Tech/lgalloc/stdalloc.cpp). On
 * the Mac these are Memory Manager pointers in the application heap;
 * Dark/main.cpp routes the C library's malloc through lgalloc, so only
 * lgalloc's core blocks and pool chunks (64 KB and up) land here. NewPtr
 * gets slow with thousands of blocks in the heap, which is why the
 * game's small blocks must not come from it. */
#include <stdlib.h>
#include <string.h>

#include "thief_platform.h"

#ifdef macintosh
#include <MacMemory.h>

void *ThiefSysAlloc(unsigned long size)
{
    return NewPtr((Size)size);
}

void *ThiefSysRealloc(void *block, unsigned long size)
{
    unsigned long old;
    void *moved;

    if (block == NULL)
        return ThiefSysAlloc(size);
    old = (unsigned long)GetPtrSize((Ptr)block);
    SetPtrSize((Ptr)block, (Size)size);
    if (MemError() == noErr)
        return block;
    moved = NewPtr((Size)size);
    if (moved == NULL)
        return NULL;
    memcpy(moved, block, size < old ? size : old);
    DisposePtr((Ptr)block);
    return moved;
}

void ThiefSysFree(void *block)
{
    if (block != NULL)
        DisposePtr((Ptr)block);
}

unsigned long ThiefSysSize(void *block)
{
    return (unsigned long)GetPtrSize((Ptr)block);
}

#else
#include <malloc.h>

void *ThiefSysAlloc(unsigned long size)
{
    return malloc(size);
}

void *ThiefSysRealloc(void *block, unsigned long size)
{
    return realloc(block, size);
}

void ThiefSysFree(void *block)
{
    free(block);
}

unsigned long ThiefSysSize(void *block)
{
    return (unsigned long)malloc_usable_size(block);
}
#endif
