// Thief PPC host test: lgalloc's chain (Tech/lgalloc) under random
// alloc/realloc/free traffic. Every live block carries a pattern that is
// checked before it is freed or moved, and the bookkeeping of
// cPrimaryMalloc must return to zero.
//
//   g++ -m32 -std=gnu++98 -I retro68/Tech/lg -I retro68/Tech/lgalloc \
//       -I retro68/Platform -idirafter retro68/Platform/win32-include \
//       tests/host/lgalloc_test.cpp retro68/Tech/lgalloc/*.cpp \
//       -x c retro68/Platform/thief_mem.c -o lgalloc_test && ./lgalloc_test

#include <stdio.h>
#include <stdlib.h>

#include "allocapi.h"

extern "C" void CriticalMsg(const char *text, const char *file, int line)
{
    fprintf(stderr, "CriticalMsg: %s (%s:%d)\n", text, file, line);
    exit(1);
}

extern "C" const char *LogFmt(const char *format, ...)
{
    return format;
}

#define SLOTS 4000

static unsigned char *s_pBlock[SLOTS];
static unsigned long s_nSize[SLOTS];

static unsigned long RandomSize()
{
    switch (rand() % 8) {
    case 0:
        return 1024 + rand() % 3000;
    case 1:
        return 4096 + rand() % 200000;
    default:
        return 1 + rand() % 300;
    }
}

static void Fill(int slot)
{
    unsigned long i;

    for (i = 0; i < s_nSize[slot]; ++i)
        s_pBlock[slot][i] = (unsigned char)(slot * 31 + i);
}

static void Check(int slot, unsigned long bytes)
{
    unsigned long i;

    for (i = 0; i < bytes; ++i) {
        if (s_pBlock[slot][i] != (unsigned char)(slot * 31 + i)) {
            fprintf(stderr, "slot %d corrupt at %lu of %lu\n", slot, i, s_nSize[slot]);
            exit(1);
        }
    }
}

int main()
{
    long step;
    int slot;

    HeapInit();
    srand(1999);
    for (step = 0; step < 400000; ++step) {
        slot = rand() % SLOTS;
        if (s_pBlock[slot] == NULL) {
            s_nSize[slot] = RandomSize();
            s_pBlock[slot] = (unsigned char *)g_pMalloc->Alloc(s_nSize[slot]);
            if (g_pMalloc->GetSize(s_pBlock[slot]) < s_nSize[slot]) {
                fprintf(stderr, "GetSize too small\n");
                return 1;
            }
            Fill(slot);
        } else if (rand() % 3 == 0) {
            unsigned long size = RandomSize();

            Check(slot, s_nSize[slot] < size ? s_nSize[slot] : size);
            s_pBlock[slot] = (unsigned char *)g_pMalloc->Realloc(s_pBlock[slot], size);
            s_nSize[slot] = size;
            Fill(slot);
        } else {
            Check(slot, s_nSize[slot]);
            g_pMalloc->Free(s_pBlock[slot]);
            s_pBlock[slot] = NULL;
        }
    }
    printf("peak %lu bytes in use\n", g_pAllocLimits->peakAlloc);
    for (slot = 0; slot < SLOTS; ++slot) {
        if (s_pBlock[slot] != NULL) {
            Check(slot, s_nSize[slot]);
            g_pMalloc->Free(s_pBlock[slot]);
        }
    }
    if (g_pAllocLimits->totalAlloc != 0) {
        fprintf(stderr, "%lu bytes still counted\n", g_pAllocLimits->totalAlloc);
        return 1;
    }
    printf("lgalloc: ok\n");
    return 0;
}
