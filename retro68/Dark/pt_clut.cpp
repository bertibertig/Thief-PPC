// Thief PPC: pt_clut.c (portal): the colour lookup tables a cell is seen
// through (see pt_clut.h).
//
// pt_get_clut (Dromed.exe 0x00549650) returns a single clut as it is
// and composes a chain into one of 4 tables, taken in turn: the first
// link's clut_id, then its clut_id2, then each next link's ids, every
// clut applied to the result of the ones before. The ids of up to 8
// cluts are kept with each table, so the same chain is found again
// (compare_clut_chain 0x005497F0); a longer chain is built every time.

#include "pt_clut.h"

#include <string.h>

uchar *pt_clut_list[256];     // Dromed.exe 0x00F8EB20

#define CLUT_CACHE_SIZE 4
#define CLUT_CACHE_IDSIZE 8

static uchar s_aCache[CLUT_CACHE_SIZE][256];
static uchar s_aCacheIds[CLUT_CACHE_SIZE][CLUT_CACHE_IDSIZE];
static uchar s_aCacheLen[CLUT_CACHE_SIZE];
static int s_nRef;

// Dromed.exe 0x005497F0: the chain's ids are cache entry n's.
static int compare_clut_chain(const ClutChain *cc, int n)
{
    int i = 0, len = s_aCacheLen[n];

    for (; cc; cc = cc->next) {
        if (i >= len || cc->clut_id != s_aCacheIds[n][i++])
            return FALSE;
        if (cc->clut_id2 && (i >= len || cc->clut_id2 != s_aCacheIds[n][i++]))
            return FALSE;
    }
    return i == len;
}

static void Apply(uchar *dest, int id)
{
    const uchar *s = pt_clut_list[id];
    int j;

    for (j = 0; j < 256; ++j)
        dest[j] = s[dest[j]];
}

// Dromed.exe 0x00549650
uchar *pt_get_clut(ClutChain *cc)
{
    uchar *dest;
    int i, n;

    if (!cc->next && !cc->clut_id2)
        return pt_clut_list[cc->clut_id];
    for (i = 0; i < CLUT_CACHE_SIZE; ++i)
        if (s_aCacheLen[i] && s_aCacheIds[i][0] == cc->clut_id && compare_clut_chain(cc, i))
            return s_aCache[i];
    if (++s_nRef == CLUT_CACHE_SIZE)
        s_nRef = 0;
    dest = s_aCache[s_nRef];
    memcpy(dest, pt_clut_list[cc->clut_id], 256);
    n = 0;
    for (; cc; cc = cc->next) {
        if (n > 0)
            Apply(dest, cc->clut_id);
        if (n < CLUT_CACHE_IDSIZE)
            s_aCacheIds[s_nRef][n] = cc->clut_id;
        ++n;
        if (cc->clut_id2) {
            Apply(dest, cc->clut_id2);
            if (n < CLUT_CACHE_IDSIZE)
                s_aCacheIds[s_nRef][n] = cc->clut_id2;
            ++n;
        }
    }
    s_aCacheLen[s_nRef] = (uchar)(n <= CLUT_CACHE_IDSIZE ? n : 0);
    return dest;
}
