// Thief PPC: the tag database tree (framewrk\tagdbdat.cpp), read side and
// partial-set matching.
//
// cTagDBDatabase::Load (Dromed.exe 0x00456B30), per node:
//   data count s32, then per datum: data s32, weight f32
//   branch count s32, then per branch (cBranch::Load 0x00455A90): the
//   key (type u32, then min s32 and max s32 or eight enum bytes), then the
//   child node
// MatchPartialSetRecursively (0x004564F0): a node's data count when no
// required input is left; then the inputs and the branches are walked in
// key type order, an input whose type no branch has is skipped (unless it
// is required: then the search below this node ends), and every branch of
// the input's type whose key matches is searched with the next input and
// the weight plus the input's.

#include "tagdb.h"

#include <stdlib.h>

int TagDBNodeLoad(cTagDBNode *node, cBlockReader *r, int depth)
{
    int i;

    node->numData = node->numBranches = 0;
    node->data = NULL;
    node->keys = NULL;
    node->children = NULL;
    if (depth > 256)
        return FALSE;
    i = (int)r->S32();
    if (!r->ok || i < 0 || i > 65536)
        return FALSE;
    node->data = (sTagDBData *)f_malloc(sizeof(sTagDBData) * (i ? i : 1));
    node->numData = i;
    for (i = 0; i < node->numData; ++i) {
        node->data[i].data = r->S32();
        node->data[i].weight = r->F32();
    }
    i = (int)r->S32();
    if (!r->ok || i < 0 || i > 65536)
        return FALSE;
    node->keys = (sTagDBKey *)f_malloc(sizeof(sTagDBKey) * (i ? i : 1));
    node->children = (cTagDBNode *)f_malloc(sizeof(cTagDBNode) * (i ? i : 1));
    for (int k = 0; k < i; ++k) {
        sTagDBKey *key = &node->keys[k];

        key->type = r->U32();
        if (r->Have(8)) {
            int j;

            for (j = 0; j < 8; ++j)
                key->en[j] = r->p[j];
        }
        key->min = r->S32();
        key->max = r->S32();
        node->numBranches = k + 1;
        if (!TagDBNodeLoad(&node->children[k], r, depth + 1))
            return FALSE;
    }
    return r->ok;
}

void TagDBNodeFree(cTagDBNode *node)
{
    int i;

    for (i = 0; i < node->numBranches; ++i)
        TagDBNodeFree(&node->children[i]);
    if (node->data)
        f_free(node->data);
    if (node->keys)
        f_free(node->keys);
    if (node->children)
        f_free(node->children);
    node->data = NULL;
    node->keys = NULL;
    node->children = NULL;
    node->numData = node->numBranches = 0;
}

cTagDBOutput::~cTagDBOutput()
{
    if (items)
        f_free(items);
}

void cTagDBOutput::Append(long data, float weight)
{
    if (count == size) {
        sTagDBData *grown = (sTagDBData *)f_malloc(sizeof(sTagDBData) * (size * 2 + 8));

        if (items) {
            memcpy(grown, items, sizeof(sTagDBData) * count);
            f_free(items);
        }
        items = grown;
        size = size * 2 + 8;
    }
    items[count].data = data;
    items[count].weight = weight;
    ++count;
}

// cTagDBInput::FoundAllRequired
static int FoundAllRequired(const sTagDBInputTag *in, int start, int n)
{
    int i;

    for (i = start; i < n; ++i)
        if (in[i].flags & kTagDBInputFlagRequired)
            return FALSE;
    return TRUE;
}

static int MatchRecursively(const cTagDBNode *node, const sTagDBInputTag *in, int n, cTagDBOutput *out, int index,
                            float weight)
{
    int rv = FALSE, i = index, b = 0;

    if (FoundAllRequired(in, index, n) && node->numData) {
        int k;

        // CopyDataToOutput
        for (k = 0; k < node->numData; ++k)
            out->Append(node->data[k].data, node->data[k].weight + weight);
        rv = TRUE;
    }
    if (index == n)
        return rv;
    while (i < n && b < node->numBranches) {
        ulong type = in[i].type;

        if (type < node->keys[b].type) {
            if (in[i].flags & kTagDBInputFlagRequired)
                return rv;
            ++i;
            continue;
        }
        if (node->keys[b].type < type) {
            ++b;
            continue;
        }
        while (b < node->numBranches && node->keys[b].type == type) {
            if (TagDBKeyMatch(&node->keys[b], &in[i]))
                rv |= MatchRecursively(&node->children[b], in, n, out, i + 1, weight + in[i].weight);
            ++b;
        }
    }
    return rv;
}

// cTagDBDatabase::MatchPartialSet (0x004564A0)
int TagDBMatchPartialSet(const cTagDBNode *node, sTagDBInputTag *in, int n, cTagDBOutput *out)
{
    TagDBInputSort(in, n);
    out->count = 0;
    return MatchRecursively(node, in, n, out, 0, 0.0f);
}
