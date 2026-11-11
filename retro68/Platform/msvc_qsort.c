/* Thief PPC: the MSVC C runtime's qsort (Dromed.exe 0x00654790, qsort.c
 * of the statically linked CRT). Not stable: where the engine sorts
 * elements with equal keys (the application aggregate's members by
 * priority, connection sets), the order that comes out is part of the
 * behaviour, so code that sorts such arrays calls this instead of the
 * Mac's qsort.
 *
 * Quicksort on the middle element with an explicit stack, the smaller
 * part first; parts of 8 elements or fewer go through shortsort
 * (0x00654940), which moves the first largest element to the end. */
#include <string.h>

#include "thief_platform.h"

#define CUTOFF 8

/* 0x006549A0 */
static void Swap(char *a, char *b, size_t width)
{
    char t;

    if (a != b) {
        while (width-- != 0) {
            t = *a;
            *a++ = *b;
            *b++ = t;
        }
    }
}

/* 0x00654940 */
static void ShortSort(char *lo, char *hi, size_t width, int (*compare)(const void *, const void *))
{
    char *p, *max;

    while (hi > lo) {
        max = lo;
        for (p = lo + width; p <= hi; p += width) {
            if (compare(p, max) > 0)
                max = p;
        }
        Swap(max, hi, width);
        hi -= width;
    }
}

void MsvcQSort(void *base, size_t num, size_t width, int (*compare)(const void *, const void *))
{
    char *lo, *hi, *mid, *loguy, *higuy;
    char *lostk[30], *histk[30];
    size_t size;
    int stkptr;

    if (num < 2 || width == 0)
        return;
    stkptr = 0;
    lo = (char *)base;
    hi = (char *)base + width * (num - 1);

recurse:
    size = (size_t)(hi - lo) / width + 1;
    if (size <= CUTOFF) {
        ShortSort(lo, hi, width, compare);
    } else {
        mid = lo + (size / 2) * width;
        Swap(mid, lo, width);
        loguy = lo;
        higuy = hi + width;
        for (;;) {
            do {
                loguy += width;
            } while (loguy <= hi && compare(loguy, lo) <= 0);
            do {
                higuy -= width;
            } while (higuy > lo && compare(higuy, lo) >= 0);
            if (higuy < loguy)
                break;
            Swap(loguy, higuy, width);
        }
        Swap(lo, higuy, width);
        if (higuy - 1 - lo >= hi - loguy) {
            if (lo + width < higuy) {
                lostk[stkptr] = lo;
                histk[stkptr] = higuy - width;
                ++stkptr;
            }
            if (loguy < hi) {
                lo = loguy;
                goto recurse;
            }
        } else {
            if (loguy < hi) {
                lostk[stkptr] = loguy;
                histk[stkptr] = hi;
                ++stkptr;
            }
            if (lo + width < higuy) {
                hi = higuy - width;
                goto recurse;
            }
        }
    }
    --stkptr;
    if (stkptr >= 0) {
        lo = lostk[stkptr];
        hi = histk[stkptr];
        goto recurse;
    }
}
