// Thief PPC: x:\prj\tech\libsrc\comtools\interset.h: the aggregate's table
// of interfaces by GUID (101 buckets).
#ifndef INTERSET_H
#define INTERSET_H

#include "comtools.h"
#include "hashset.h"
#include "hashfns.h"

// One interface of the aggregate (0x1C bytes in the original, with the
// unused name as a cAnsiStr).
struct cInterfaceInfo {
    const GUID *pID;
    IUnknown *pUnknown;
};

struct cGUIDHashFunctions {
    static uint Hash(const GUID *id) { return HashGUID(id); }
    static int IsEqual(const GUID *left, const GUID *right) { return IsEqualGUID(left, right); }
};

class cInterfaceTable : public cHashSet<cInterfaceInfo *, const GUID *, cGUIDHashFunctions> {
public:
    cInterfaceTable();
    ~cInterfaceTable();

    // Dromed.exe 0x005DAA90: delete every node (not the interfaces).
    void DestroyAll();
    // Release every interface; with fDelete also delete the nodes.
    long ReleaseAll(int fDelete);

protected:
    virtual tHashSetKey GetKey(tHashSetNode node) const;
};

#endif
