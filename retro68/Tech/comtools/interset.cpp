// Thief PPC: x:\prj\tech\libsrc\comtools\interset.cpp.

#include "interset.h"

// Dromed.exe 0x005DA920
cInterfaceTable::cInterfaceTable() : cHashSet<cInterfaceInfo *, const GUID *, cGUIDHashFunctions>(101)
{
}

cInterfaceTable::~cInterfaceTable()
{
    DestroyAll();
}

// Dromed.exe 0x005DAA80
tHashSetKey cInterfaceTable::GetKey(tHashSetNode node) const
{
    return (tHashSetKey)((cInterfaceInfo *)node)->pID;
}

// Dromed.exe 0x005DAA90
void cInterfaceTable::DestroyAll()
{
    tHashSetHandle handle;
    cInterfaceInfo *info;

    while ((info = GetFirst(handle)) != NULL) {
        RemoveByHandle(handle);
        delete info;
    }
}

// Dromed.exe 0x005DA940: always from the first node, since removing ends
// the scan.
long cInterfaceTable::ReleaseAll(int fDelete)
{
    tHashSetHandle handle;
    cInterfaceInfo *info;

    while ((info = GetFirst(handle)) != NULL) {
        RemoveByHandle(handle);
        SafeRelease(info->pUnknown);
        if (fDelete)
            delete info;
    }
    return 0;
}
