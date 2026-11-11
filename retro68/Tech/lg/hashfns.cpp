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

#include "comtools.h"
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

// Dromed.exe 0x005D1260: the four bytes of the value, low byte first, the
// even chain over bytes 0, 1, 3 and the odd one over 1, 0, 2, as in the
// original.
unsigned HashPtr(const void *pointer)
{
    unsigned value = (unsigned)(size_t)pointer;
    unsigned b0 = value & 0xFF, b1 = (value >> 8) & 0xFF;
    unsigned b2 = (value >> 16) & 0xFF, b3 = value >> 24;
    unsigned even, odd;

    if (!s_bPermutationReady)
        MakePermutation();
    even = s_Permutation[b3 ^ s_Permutation[b1 ^ s_Permutation[b0]]];
    odd = s_Permutation[b2 ^ s_Permutation[s_Permutation[b1] ^ b0]];
    return (even << 8) | odd;
}

// Dromed.exe 0x005D12D0: the bytes as they lie in memory.
unsigned HashThing(const void *thing, int size)
{
    const unsigned char *p = (const unsigned char *)thing;
    unsigned even = 0, odd = 0;

    if (!s_bPermutationReady)
        MakePermutation();
    while (size != 0) {
        even = s_Permutation[*p ^ even];
        if (size == 1)
            break;
        odd = s_Permutation[p[1] ^ odd];
        p += 2;
        size -= 2;
    }
    return (even << 8) | odd;
}

// Dromed.exe 0x005D1130: the GUID's 16 bytes in Windows memory order
// (Data1, Data2 and Data3 little-endian), independent of the host's byte
// order. The original runs two chains over the bytes in this order:
// even 0 3 1 7 5 11 9 15 13, odd 1 2 0 6 4 10 8 14 12 (each starting
// from the first byte's table entry, then entry[previous ^ byte]).
unsigned HashGUID(const struct _GUID *guid)
{
    static const unsigned char kEven[9] = { 0, 3, 1, 7, 5, 11, 9, 15, 13 };
    static const unsigned char kOdd[9] = { 1, 2, 0, 6, 4, 10, 8, 14, 12 };
    unsigned char bytes[16];
    unsigned even, odd;
    int i;

    bytes[0] = (unsigned char)guid->Data1;
    bytes[1] = (unsigned char)(guid->Data1 >> 8);
    bytes[2] = (unsigned char)(guid->Data1 >> 16);
    bytes[3] = (unsigned char)(guid->Data1 >> 24);
    bytes[4] = (unsigned char)guid->Data2;
    bytes[5] = (unsigned char)(guid->Data2 >> 8);
    bytes[6] = (unsigned char)guid->Data3;
    bytes[7] = (unsigned char)(guid->Data3 >> 8);
    for (i = 0; i < 8; ++i)
        bytes[8 + i] = guid->Data4[i];
    if (!s_bPermutationReady)
        MakePermutation();
    even = s_Permutation[bytes[kEven[0]]];
    odd = s_Permutation[bytes[kOdd[0]]];
    for (i = 1; i < 9; ++i) {
        even = s_Permutation[even ^ bytes[kEven[i]]];
        odd = s_Permutation[odd ^ bytes[kOdd[i]]];
    }
    return (even << 8) | odd;
}
