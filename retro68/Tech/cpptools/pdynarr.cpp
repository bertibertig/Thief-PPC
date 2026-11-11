// Thief PPC: x:\prj\tech\libsrc\cpptools\pdynarr.cpp and the sort of
// pdynarr.h (inlined into its users in the original).

#include "pdynarr.h"

tPriorityFn cPriDynArrayCompareHolder::gm_pfnGetPriority;

// Dromed.exe 0x006650F0
int cPriDynArrayCompareHolder::Compare(const void *left, const void *right)
{
    return gm_pfnGetPriority(left) - gm_pfnGetPriority(right);
}

// pdynarr.h cPriDynArray::Sort, as inlined in
// cGenericAggregate::Init 0x005DA330 and cCOMConnectionSetBase::GetFirst.
void cPriDynArrayCompareHolder::Sort(void *items, uint count, uint size, tPriorityFn priority)
{
    if (gm_pfnGetPriority != NULL)
        CriticalMsg("Already sorting!", "x:\\prj\\tech\\h\\pdynarr.h", 0x2B);
    gm_pfnGetPriority = priority;
    if (items != NULL)
        MsvcQSort(items, count, size, Compare);
    gm_pfnGetPriority = NULL;
}
