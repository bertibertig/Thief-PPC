// Thief PPC: name maps (framewrk\namemap.cpp), the read side.
//
// cNameMap::Load (Dromed.exe 0x00423FF0):
//   upper bound s32, lower bound s32, count s32 (upper - lower + 1),
//   then per id a marker char: '+' and a Label (16 chars, NUL-terminated)
//   or '-' for an unused id.
// The original keeps a hash table from name to id beside the array
// (CrossIndex); the port searches the array, the maps are small and only
// asked at load.

#include "namemap.h"

#include <stdlib.h>
#include <strings.h>

int cNameMap::Load(cBlockReader *r)
{
    int upper, i;

    Clear();
    upper = (int)r->S32();
    lower = (int)r->S32();
    count = (int)r->S32();
    if (!r->ok || count < 0 || count > 65536 || (count != 0 && upper - lower + 1 != count)) {
        count = 0;
        return FALSE;
    }
    names = (char(*)[16])f_malloc(16 * (count ? count : 1));
    for (i = 0; i < count; ++i) {
        uchar marker = r->U8();

        names[i][0] = 0;
        if (marker == '+') {
            r->Bytes(names[i], 16);
            names[i][15] = 0;
        } else if (marker != '-') {
            r->ok = FALSE;
        }
        if (!r->ok) {
            Clear();
            return FALSE;
        }
    }
    return TRUE;
}

void cNameMap::Clear()
{
    if (names)
        f_free(names);
    names = NULL;
    count = 0;
}

const char *cNameMap::NameFromID(int id) const
{
    id -= lower;
    if (id < 0 || id >= count || names[id][0] == 0)
        return NULL;
    return names[id];
}

int cNameMap::IDFromName(const char *name) const
{
    int i;

    for (i = 0; i < count; ++i)
        if (names[i][0] && strcasecmp(names[i], name) == 0)
            return i + lower;
    return -1;
}
