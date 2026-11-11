// Thief PPC: x:\prj\tech\libsrc\comtools\pguidset.cpp.

#include "pguidset.h"
#include "pdynarr.h"

static const char kFile[] = "x:\\prj\\tech\\libsrc\\comtools\\pguidset.cpp";

// Dromed.exe 0x005DAB20
static int GetEntryPtrPriority(const void *entry)
{
    return (*(sPriGuidSetEntry *const *)entry)->priority;
}

// The sort at the start of cGenericAggregate::Init 0x005DA330.
void cPriGuidSetBase::Sort(cDynArray<sPriGuidSetEntry *> &entries, const sAbsoluteConstraint *constraints,
                           uint count)
{
    cPriDynArrayCompareHolder::Sort(entries.AsPointer(), entries.Size(), sizeof(sPriGuidSetEntry *),
                                    GetEntryPtrPriority);
    if (count != 0)
        ApplyConstraints(entries, constraints, count);
}

// Dromed.exe 0x005DAB30: for each constraint, the last entry with the
// first ID and the last with the second; with equal priorities, a second
// that stands before the first swaps places with it. Different priorities
// in the wrong order cannot be fixed.
void cPriGuidSetBase::ApplyConstraints(cDynArray<sPriGuidSetEntry *> &entries,
                                       const sAbsoluteConstraint *constraints, uint count)
{
    uint n = entries.Size(), passes = 0, c, i;
    int changed = TRUE;
    sPriGuidSetEntry **first, **second, *swap;

    while (passes < 1000) {
        ++passes;
        changed = FALSE;
        for (c = 0; c < count; ++c) {
            const sAbsoluteConstraint &constraint = constraints[c];

            if (IsEqualGUID(constraint.pFirst, constraint.pSecond))
                CriticalMsg("Cannot constrain an item against itself", kFile, 0x31);
            first = NULL;
            second = NULL;
            for (i = 0; i < n; ++i) {
                if (IsEqualGUID(entries[i]->pID, constraint.pFirst))
                    first = &entries[i];
            }
            if (first == NULL)
                continue;
            for (i = 0; i < n; ++i) {
                if (IsEqualGUID(entries[i]->pID, constraint.pSecond))
                    second = &entries[i];
            }
            if (second == NULL)
                continue;
            if ((*first)->priority == (*second)->priority) {
                if (second < first) {
                    swap = *first;
                    *first = *second;
                    *second = swap;
                    changed = TRUE;
                }
            } else if (second <= first) {
                CriticalMsg("Cannot resolve constraint because of priorities", kFile, 0x59);
            }
        }
        if (!changed)
            break;
    }
    if (changed)
        CriticalMsg("Failed to resolve constraints", kFile, 0x5F);
}
