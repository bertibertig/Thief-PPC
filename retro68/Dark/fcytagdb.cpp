// Thief PPC: the fancy tag database (framewrk\fcytagdb.cpp), read side.
//
// cFancyTagDatabase::Load (Dromed.exe 0x00412550): tag count u32, then
// per tag (sTagInfo): mandatory s32, weight f32; category count s32 (must
// be the number of actor types the database was made for), then one tag
// database tree per category.
// GetMatches (0x004128B0) marks the inputs whose tag is mandatory as
// required and matches the category's tree with them
// (MatchPartialSet).

#include "tagdb.h"

#include <stdlib.h>

int cFancyTagDatabase::Load(cBlockReader *r, int categories)
{
    int i, n;

    Clear();
    n = (int)r->U32();
    if (!r->ok || n < 0 || n > 65536)
        return FALSE;
    tags = (sTagInfo *)f_malloc(sizeof(sTagInfo) * (n ? n : 1));
    numTags = n;
    for (i = 0; i < n; ++i) {
        tags[i].isMandatory = r->S32();
        tags[i].weight = r->F32();
    }
    n = (int)r->S32();
    if (!r->ok || n != categories)
        return FALSE;
    trees = (cTagDBNode *)f_malloc(sizeof(cTagDBNode) * (n ? n : 1));
    memset(trees, 0, sizeof(cTagDBNode) * (n ? n : 1));
    for (i = 0; i < n; ++i) {
        numCategories = i + 1;
        if (!TagDBNodeLoad(&trees[i], r, 0))
            return FALSE;
    }
    return TRUE;
}

void cFancyTagDatabase::Clear()
{
    int i;

    for (i = 0; i < numCategories; ++i)
        TagDBNodeFree(&trees[i]);
    if (trees)
        f_free(trees);
    if (tags)
        f_free(tags);
    trees = NULL;
    tags = NULL;
    numTags = numCategories = 0;
}

int cFancyTagDatabase::GetMatches(int category, sTagDBInputTag *in, int n, cTagDBOutput *out)
{
    int i;

    if (category < 0 || category >= numCategories)
        return FALSE;
    for (i = 0; i < n; ++i)
        if (in[i].type < (ulong)numTags && tags[in[i].type].isMandatory)
            in[i].flags |= kTagDBInputFlagRequired;
    return TagDBMatchPartialSet(&trees[category], in, n, out);
}
