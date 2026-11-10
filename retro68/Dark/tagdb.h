// Thief PPC: the tag database (framewrk\tagdbkey.cpp, tagdbin.cpp,
// tagdbdat.cpp, fcytagdb.cpp), read side and partial-set matching, as the
// motion database uses it.
#ifndef TAGDB_H
#define TAGDB_H

#include "blockread.h"

#define kTagDBInputFlagRequired 1
#define kTagDBInputFlagEnum 2
#define kTagDBKeyEnumUnused 255

// cTagDBKey: a range of values or up to eight enum values (12 bytes).
struct sTagDBKey {
    ulong type;
    long min, max;
    uchar en[8];                // the same 8 bytes as min, max
};

// sTagDBData: the datum (a schema index) and its weight.
struct sTagDBData {
    long data;
    float weight;
};

// cTagDBInputTag
struct sTagDBInputTag {
    ulong type;
    long value;
    int flags;
    float weight;
};

// cTagDBDatabase: a node with its data and the branches below it, sorted
// by key type.
struct cTagDBNode {
    int numData, numBranches;
    sTagDBData *data;
    sTagDBKey *keys;
    cTagDBNode *children;
};

int TagDBKeyMatch(const sTagDBKey *key, const sTagDBInputTag *tag);
void TagDBInputSort(sTagDBInputTag *in, int n);
int TagDBNodeLoad(cTagDBNode *node, cBlockReader *r, int depth);
void TagDBNodeFree(cTagDBNode *node);

// cTagDBOutput: matches with their weights.
struct cTagDBOutput {
    sTagDBData *items;
    int count, size;

    cTagDBOutput() : items(NULL), count(0), size(0) {}
    ~cTagDBOutput();
    void Append(long data, float weight);
};

int TagDBMatchPartialSet(const cTagDBNode *node, sTagDBInputTag *in, int n, cTagDBOutput *out);

// sTagInfo
struct sTagInfo {
    long isMandatory;
    float weight;
};

// cFancyTagDatabase: the tag declarations and one tree per category (the
// motion database's actor types).
struct cFancyTagDatabase {
    int numTags, numCategories;
    sTagInfo *tags;
    cTagDBNode *trees;

    cFancyTagDatabase() : numTags(0), numCategories(0), tags(NULL), trees(NULL) {}
    ~cFancyTagDatabase() { Clear(); }
    int Load(cBlockReader *r, int categories);
    void Clear();
    int GetMatches(int category, sTagDBInputTag *in, int n, cTagDBOutput *out);
};

#endif
