// Thief PPC: x:\prj\tech\libsrc\lg\hashfns.cpp.
//
// Both string hashes are Pearson hashes run twice in parallel: even
// characters through one byte state, odd ones through another, the
// result (even << 8) | odd. The original's permutation of 0..255 is a
// table in the executable (Dromed.exe 0x00790978) that is not derived
// from anything we can compute or load on the Mac, so the port uses its
// own permutation. Hash values only place elements in in-memory tables:
// lookups behave the same, only the iteration order of a table differs
// from Windows (findings "Config").

#include <ctype.h>

#include "hashfns.h"

static unsigned s_Permutation[256];
static bool s_bPermutationReady;

// A fixed Fisher-Yates shuffle of 0..255 (the port's own table).
static void MakePermutation()
{
    unsigned long state = 0x5EED1999UL;
    int i, j;
    unsigned swap;

    for (i = 0; i < 256; ++i)
        s_Permutation[i] = (unsigned)i;
    for (i = 255; i > 0; --i) {
        state = (state * 1664525UL + 1013904223UL) & 0xFFFFFFFFUL;
        j = (int)((state >> 8) % (unsigned long)(i + 1));
        swap = s_Permutation[i];
        s_Permutation[i] = s_Permutation[j];
        s_Permutation[j] = swap;
    }
    s_bPermutationReady = true;
}

// Dromed.exe 0x005D1080
unsigned HashString(const char *string)
{
    const unsigned char *p = (const unsigned char *)string;
    unsigned even = 0, odd = 0;

    if (!s_bPermutationReady)
        MakePermutation();
    while (*p != 0) {
        even = s_Permutation[*p ^ even];
        if (p[1] == 0)
            break;
        odd = s_Permutation[p[1] ^ odd];
        p += 2;
    }
    return (even << 8) | odd;
}

// Dromed.exe 0x005D10C0: the same on upper-cased characters.
unsigned HashStringCaseless(const char *string)
{
    const unsigned char *p = (const unsigned char *)string;
    unsigned even = 0, odd = 0, c;

    if (!s_bPermutationReady)
        MakePermutation();
    c = (unsigned)toupper(*p);
    while (c != 0) {
        even = s_Permutation[c ^ even];
        c = (unsigned)toupper(p[1]);
        if (c == 0)
            break;
        odd = s_Permutation[c ^ odd];
        c = (unsigned)toupper(p[2]);
        p += 2;
    }
    return (even << 8) | odd;
}
