// Thief PPC: src\main.cpp. So far only what x:\prj\tech\h\allocovr.h puts
// into it: the C library's allocator replaced by lgalloc (g_pMalloc), so
// every malloc and operator new of the game, the C++ runtime and SDL goes
// through the pools; and AppMain, which runs the loop in the game's
// primordial mode.
//
// Retro68's own malloc (libretrocrt malloc.c, one NewPtr per block) is
// kept out by defining every symbol of that object here, including the
// newlib reentrant entry points and the referenceMyMalloc hook its
// startup code pulls the object in with.

#include "appcore.h"
#include "appagg.h"
#include "init.h"
#include "loopapi.h"

// The mode the loop starts in (the mission loop's, dark_init_game).
sLoopInstantiator *gPrimordialMode;

// Dromed.exe 0x0066A160
long AppMain(int, const char *[])
{
    ILoop *loop = AppGetObj(ILoop);

    loop->Go(gPrimordialMode);
    SafeRelease(loop);
    return 0;
}

// The host build keeps glibc's allocator (tools/host_run.sh).
#ifndef THIEF_HOST

#include <errno.h>
#include <reent.h>

#include "allocapi.h"

// The CRT runs _heap_init before anything allocates; the port builds the
// chain on the first call instead (static constructors allocate too).
static inline IDebugMalloc *Malloc()
{
    if (g_pMalloc == NULL)
        HeapInit();
    return g_pMalloc;
}

extern "C" {

// Dromed.exe 0x0066A000
int LGAllocOverride()
{
    return 1;
}

// Dromed.exe 0x0066A010
void *malloc(size_t size)
{
    return Malloc()->Alloc(size);
}

// Dromed.exe 0x0066A030
void free(void *block)
{
    Malloc()->Free(block);
}

// Dromed.exe 0x0066A050
void *realloc(void *block, size_t size)
{
    return Malloc()->Realloc(block, size);
}

// Dromed.exe 0x0066A070
void *calloc(size_t count, size_t size)
{
    void *block = Malloc()->Alloc(count * size);

    if (block != NULL)
        memset(block, 0, count * size);
    return block;
}

// Dromed.exe 0x0066A0D0
size_t _msize(void *block)
{
    return Malloc()->GetSize(block);
}

// Dromed.exe 0x0066A150
int _heap_init()
{
    return HeapInit();
}

// newlib's internal entry points (stdio buffers, strdup, ...).
void *_malloc_r(struct _reent *reent, size_t size)
{
    void *block = malloc(size);

    if (block == NULL)
        reent->_errno = ENOMEM;
    return block;
}

void *_calloc_r(struct _reent *reent, size_t count, size_t size)
{
    void *block = calloc(count, size);

    if (block == NULL)
        reent->_errno = ENOMEM;
    return block;
}

void _free_r(struct _reent *, void *block)
{
    free(block);
}

void *_realloc_r(struct _reent *reent, void *block, size_t size)
{
    void *moved = realloc(block, size);

    if (moved == NULL && size != 0)
        reent->_errno = ENOMEM;
    return moved;
}

// lgalloc blocks are 4-byte aligned (as on Win32); nothing in the port
// asks for more.
void *memalign(size_t alignment, size_t size)
{
    if (alignment > 4)
        CriticalMsg(LogFmt("memalign(%lu) not supported", (unsigned long)alignment), __FILE__, __LINE__);
    return malloc(size);
}

void referenceMyMalloc()
{
}

}

#endif // THIEF_HOST
