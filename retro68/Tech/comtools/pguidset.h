// Thief PPC: x:\prj\tech\libsrc\comtools\pguidset.h: entries that carry a
// GUID and a priority (the aggregate's control list), sorted by priority
// and then reordered by "A before B" constraints.
#ifndef PGUIDSET_H
#define PGUIDSET_H

#include "aggmemb.h"
#include "dynarray.h"

// The head every entry of such a list starts with.
struct sPriGuidSetEntry {
    const GUID *pID;
    int priority;
};

class cPriGuidSetBase {
public:
    // Sort by priority; with constraints, then move entries of equal
    // priority until every constraint holds (at most 1000 passes).
    static void Sort(cDynArray<sPriGuidSetEntry *> &entries, const sAbsoluteConstraint *constraints,
                     uint count);

private:
    static void ApplyConstraints(cDynArray<sPriGuidSetEntry *> &entries,
                                 const sAbsoluteConstraint *constraints, uint count);
};

#endif
