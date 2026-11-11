// Thief PPC: src\object\linkdb.h: the link databases every standard
// relation shares: the links by source and by destination, the links by
// object pair, and the data of the managed link data stores.
#ifndef LINKDB_H
#define LINKDB_H

#include "hashpp.h"
#include "hashset.h"
#include "linkbase.h"

struct ILinkQueryDatabase;

// A link's data in a managed store: the ID, then DataSize() bytes.
struct sLinkDataNode {
    LinkID id;
    // the data follows
};

// LinkID -> data node (101 buckets, vtable 0x00686800).
class LinkDataTable : public cHashSet<sLinkDataNode *, LinkID, cHashTableFunctions<LinkID> > {
public:
    LinkDataTable() : cHashSet<sLinkDataNode *, LinkID, cHashTableFunctions<LinkID> >(101) {}
    // Port: the nodes go too (1.37 leaves them).
    virtual ~LinkDataTable();

protected:
    // Dromed.exe 0x00415EC0
    virtual tHashSetKey GetKey(tHashSetNode node) const { return (tHashSetKey)((sLinkDataNode *)node)->id; }
};

// Vtable 0x00686820 (abstract), 0x006867E8 (RealLinkDatabases).
class LinkDatabases {
public:
    virtual ~LinkDatabases() {}

    virtual LinkDataTable &DataTable() = 0;
    // A reference each.
    virtual ILinkQueryDatabase *ByObjQDB() = 0;
    virtual ILinkQueryDatabase *ToObjQDB() = 0;
    virtual ILinkQueryDatabase *BothObjQDB() = 0;

    // Dromed.exe 0x004E9C30
    static LinkDatabases *DBs() { return gm_pDBs; }
    // Dromed.exe 0x004E9C40
    static void SetDBs(LinkDatabases *dbs) { gm_pDBs = dbs; }

private:
    static LinkDatabases *gm_pDBs; // Dromed.exe 0x007DCC48
};

LinkDatabases *MakeLinkDatabases();

ILinkQueryDatabase *CreateKnownSourceLinkQueryDatabase();
ILinkQueryDatabase *CreateKnownDestLinkQueryDatabase();
ILinkQueryDatabase *SharedKnownSourceLinkQueryDatabase();
ILinkQueryDatabase *SharedKnownDestLinkQueryDatabase();
ILinkQueryDatabase *SharedBothKnownLinkQueryDatabase();

#endif
