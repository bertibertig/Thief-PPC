// Thief PPC: src\object\linkbase.h and linkid.h: the types of the link
// system. A link joins a source and a destination object in one relation
// (its flavor); a negative flavor is the inverse relation, which sees
// every link of the positive one from its destination.
//
// A LinkID packs the flavor (12 bits, signed, bits 20..31), a partition
// (4 bits, 16..19: 0 for links between two abstract objects, 1 for the
// rest) and an index into that partition (16 bits).
#ifndef LINKBASE_H
#define LINKBASE_H

#include "comtools.h"
#include "objtype.h"

typedef long LinkID;
typedef short RelationID;
typedef ulong eRelationNotifyMsg;
typedef void *RelationNotifyData;

#define LINKOBJ_WILDCARD 0
#define RELID_WILDCARD 0
#define RELID_NULL 0
#define LINKID_NULL 0

#define LINK_FLAVOR_SHF 20
#define LINK_PARTITION_SHF 16

#define LINKID_PARTITION(id) (((ulong)(id) >> LINK_PARTITION_SHF) & 0xF)
#define LINKID_RELATION(id) ((RelationID)((long)(id) >> LINK_FLAVOR_SHF))
#define LINKID_IDX(id) ((short)(id))
#define LINKID_NON_RELATION(id) ((ulong)(id) & 0xFFFFF)
#define LINKID_MAKE(flavor, part, idx) \
    ((LinkID)(((ulong)(long)(flavor) << LINK_FLAVOR_SHF) | (((ulong)(part) & 0xF) << LINK_PARTITION_SHF) | ((ulong)(idx) & 0xFFFF)))
#define LINKID_MAKE2(flavor, nonflavor) ((LinkID)(((ulong)(long)(flavor) << LINK_FLAVOR_SHF) | LINKID_NON_RELATION(nonflavor)))
// The same link seen from the inverse relation.
#define LINKID_INVERT(id) LINKID_MAKE2(-LINKID_RELATION(id), id)

struct sLink {
    ObjID source;
    ObjID dest;
    RelationID flavor;
};

// The same link seen from the inverse relation (Dromed.exe 0x004F04E0).
inline void InvertLink(sLink *link)
{
    ObjID source = link->source;

    link->source = link->dest;
    link->dest = source;
    link->flavor = -link->flavor;
}

enum eLinkPartition {
    kLinkGameSys,
    kLinkMission,
    kLinkMap,
    kNumLinkPartitions
};

enum eRelationFlags {
    kRelationTransient = 1 << 1,      // not saved
    kRelationDirectionless = 1 << 2,  // its own inverse
    kRelationNoEdit = 1 << 3,
    kRelationNetworkLocalOnly = 1 << 4,
    kRelationNetProxyChangeable = 1 << 5
};

// 0x2C bytes in 1.37 (no read_version yet).
struct sRelationDesc {
    char name[32];
    ulong flags;
    ulong version;  // current version (the minor of the L$ tag)
    ulong oldest;   // older blocks are dropped; 0 means version
};

enum eRelationDataFlags {
    kRelationDataAutoCreate = 1 << 1  // GetData makes blank data
};

struct IDataOps;

// 0x2C bytes in 1.37, plus the port's byte layout of the data (see
// DataOpsSwapLE) for the stores that make their own fixed-size ops.
struct sRelationDataDesc {
    char type[32];
    ulong size;
    ulong flags;
    IDataOps *data_ops;
    const char *layout;  // port
};

#define LINK_NO_DATA { "None", 0 }

enum eRelationListenMsg {
    kListenLinkModify = 0x0001,
    kListenLinkBirth = 0x0002,
    kListenLinkDeath = 0x0004,     // about to die
    kListenLinkPostMortem = 0x0008
};

struct sRelationListenMsg {
    ulong type;
    LinkID id;
    sLink link;
};

typedef void (*RelationListenFunc)(sRelationListenMsg *msg, void *data);

struct sRelationIter {
    RelationID relid;
};

// Which ends a query knows; the index into a relation's databases.
enum eRelationQueryCase {
    kRelationNoneKnown = 0,
    kRelationSourceKnown = 1,
    kRelationDestKnown = 2,
    kRelationBothKnown = 3,
    kRelationNumQueryCases = 4
};

enum eRelationQueryCaseSet {
    kQCaseSetNoneKnown = 1 << kRelationNoneKnown,
    kQCaseSetSourceKnown = 1 << kRelationSourceKnown,
    kQCaseSetDestKnown = 1 << kRelationDestKnown,
    kQCaseSetBothKnown = 1 << kRelationBothKnown,
    kQCaseSetAll = 0xF
};

// A query database of the relation's own instead of the shared one.
#define PrivateQDatabase(x) ((x) << 4)

struct ILinkQueryDatabase;
struct ILinkDataStore;

struct sCustomRelationDesc {
    IUnknown *store;            // ILinkStore (and its default database)
    ILinkDataStore *datastore;
    ILinkQueryDatabase *DBs[kRelationNumQueryCases];
};

#endif
