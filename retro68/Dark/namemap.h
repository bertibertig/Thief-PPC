// Thief PPC: cNameMap (namemap.cpp), the names of the motions, the motion
// archetypes and the tags, read from the motion database.
#ifndef NAMEMAP_H
#define NAMEMAP_H

#include "blockread.h"

struct cNameMap {
    int lower, count;
    char (*names)[16];          // "" for an unused index

    cNameMap() : lower(0), count(0), names(NULL) {}
    ~cNameMap() { Clear(); }
    int Load(cBlockReader *r);
    void Clear();
    // NULL when the id has no name.
    const char *NameFromID(int id) const;
    // -1 when the name is not there (case-insensitive, as Label).
    int IDFromName(const char *name) const;
};

#endif
