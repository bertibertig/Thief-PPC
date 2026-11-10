// Thief PPC: tag database keys (framewrk\tagdbkey.cpp) and the input
// order (tagdbin.cpp).

#include "tagdb.h"

// cTagDBKey::Match (Dromed.exe 0x00457190): an enum input matches one of
// the key's values up to the first unused one, any other the inclusive
// range.
int TagDBKeyMatch(const sTagDBKey *key, const sTagDBInputTag *tag)
{
    int i;

    if (tag->flags & kTagDBInputFlagEnum) {
        if (key->en[0] == tag->value)
            return TRUE;
        for (i = 1; i < 8; ++i) {
            if (key->en[i] == kTagDBKeyEnumUnused)
                return FALSE;
            if (key->en[i] == tag->value)
                return TRUE;
        }
        return FALSE;
    }
    return tag->value >= key->min && tag->value <= key->max;
}

// cTagDBInput::Sort: by key type, then value (selection sort).
void TagDBInputSort(sTagDBInputTag *in, int n)
{
    int i, j, best;

    for (i = 0; i < n - 1; ++i) {
        best = i;
        for (j = i + 1; j < n; ++j)
            if (in[best].type > in[j].type || (in[best].type == in[j].type && in[best].value > in[j].value))
                best = j;
        sTagDBInputTag t = in[i];
        in[i] = in[best];
        in[best] = t;
    }
}
