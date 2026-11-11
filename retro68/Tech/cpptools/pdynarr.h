// Thief PPC: x:\prj\tech\h\pdynarr.h and cpptools\pdynarr.cpp: arrays of
// entries that carry a priority, sorted by it (lowest first) with the
// CRT's qsort. The priority comes from a function the caller sets for the
// time of the sort; equal priorities keep MSVC's qsort order.
#ifndef PDYNARR_H
#define PDYNARR_H

#include "lg.h"

typedef int (*tPriorityFn)(const void *entry);

class cPriDynArrayCompareHolder {
public:
    // Sort count entries of size bytes at items by priority.
    static void Sort(void *items, uint count, uint size, tPriorityFn priority);

protected:
    static int Compare(const void *left, const void *right);
    static tPriorityFn gm_pfnGetPriority;
};

#endif
