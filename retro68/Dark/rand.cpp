// Thief PPC: rand.cpp: the game's random numbers.
//
// Rand250 is the R250 generator (Kirkpatrick and Stoll): 250 words, each
// new number the XOR of the word at index1 and the one 103 places further
// on, written back at index1. Rand250Seed fills the table, makes 32 words
// along a diagonal linearly independent (word 3 + 7k gets bit 31 - k and
// loses the bits above it) and draws 1000 numbers. RandInit seeds it from
// the clock (timeGetTime, recorded as "DarkRandSeed" by the recorder), so
// every run differs. The original fills the table from a mix of hashes
// and two other generators (HashPtr, RndLc16, the C library's rand); the
// port fills it with the same linear congruential step alone, which only
// changes which sequence a given seed gives.

#include "rand.h"

#include "lg.h"
#include "PortDebug.h"

#define R250_SIZE 250
#define R250_LAG 103

static ulong g_R250Table[R250_SIZE];  // Dromed.exe 0x007B02C0
static int g_R250Index1, g_R250Index2;
static int s_bInitialised;            // 0x007B02BC

// Dromed.exe 0x00401000
long Rand250(void)
{
    ulong r = g_R250Table[g_R250Index1] ^ g_R250Table[g_R250Index2];

    g_R250Table[g_R250Index1] = r;
    if (++g_R250Index1 == R250_SIZE)
        g_R250Index1 = 0;
    if (++g_R250Index2 == R250_SIZE)
        g_R250Index2 = 0;
    return (long)r;
}

// Dromed.exe 0x00401050
void Rand250Seed(int seed)
{
    ulong x = (ulong)seed, mask = 0xFFFFFFFFUL, bit = 0x80000000UL;
    int i;

    for (i = 0; i < R250_SIZE; ++i) {
        ulong hi;

        x = x * 0x41C64E6DUL + 0x3039;
        hi = x & 0xFFFF0000UL;
        x = x * 0x41C64E6DUL + 0x3039;
        g_R250Table[i] = hi | (x >> 16);
    }
    for (i = 3; bit != 0; i += 7, bit >>= 1, mask >>= 1)
        g_R250Table[i] = (g_R250Table[i] & mask) | bit;
    g_R250Index1 = 0;
    g_R250Index2 = R250_LAG;
    for (i = 0; i < 1000; ++i)
        Rand250();
}

// Dromed.exe 0x00401150
void RandInit(void)
{
    ulong seed;

    if (!PortDebugRandSeed(&seed))
        seed = (ulong)GetTickCount();
    Rand250Seed((int)seed);
    s_bInitialised = TRUE;
}

// Dromed.exe 0x004011C0
int Rand(void)
{
    if (!s_bInitialised)
        RandInit();
    return (int)(Rand250() & 0x7FFF);
}

// Dromed.exe 0x004011E0
int RandRange(int low, int high)
{
    if (high <= low)
        return low;
    return Rand() % (high - low + 1) + low;
}
