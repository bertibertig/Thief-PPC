// Thief PPC: src\object\objtype.h and objnotif.h: object IDs, the object
// system's notification messages and the save/load partitions.
//
// Concrete objects (things in the world) have IDs above 0, abstract ones
// (archetypes, metaproperties) below 0; -1 is the root archetype.
#ifndef OBJTYPE_H
#define OBJTYPE_H

#include "lg.h"

typedef int ObjID;

#define OBJ_NULL 0
#define ROOT_ARCHETYPE (-1)
#define OBJ_IS_ABSTRACT(obj) ((ObjID)(obj) < (ObjID)0)
#define OBJ_IS_CONCRETE(obj) ((ObjID)(obj) > (ObjID)0)

// Which objects to create or iterate.
typedef ulong eObjConcreteness;
enum {
    kObjectConcrete = 1,
    kObjectAbstract = 2,
    kObjectAll = 3
};

// Messages to object listeners and the managers' Notify. The low byte is
// the message, bits 8..15 the partition (database messages only).
typedef ulong eObjNotifyMsg;
enum {
    kObjNotifyCreate = 0,
    kObjNotifyDelete = 1,
    kObjNotifyLoadObj = 2,
    kObjNotifyBeginCreate = 3,
    kObjNotifyDatabase = 0x80000000,
    kObjNotifyReset = kObjNotifyDatabase | 0,
    kObjNotifyLoad = kObjNotifyDatabase | 1,
    kObjNotifySave = kObjNotifyDatabase | 2,
    kObjNotifyDefault = kObjNotifyDatabase | 3,
    kObjNotifyPostLoad = kObjNotifyDatabase | 4
};
#define NOTIFY_MSG(m) ((m) & 0x800000FF)
#define NOTIFY_PARTITION(m) ((m) & 0x0000FF00)

// The data of a message: an ObjID, or the tag file of a database message.
typedef void *ObjNotifyData;

// Partitions of the object space for save and load: concrete and abstract,
// and the concrete sub-partitions decided by filters.
typedef ulong eObjPartition;
enum {
    kObjPartConcrete = 0x100,
    kObjPartAbstract = 0x200,
    kObjPartBriefcase = 0x400,
    kObjPartTerrain = 0x800,
    kObjPartMission = 0x1000,
    kObjParts = kObjPartConcrete | kObjPartAbstract,
    kObjConcreteSubparts = kObjPartBriefcase | kObjPartTerrain | kObjPartMission
};

typedef void (*ObjListenerFunc)(ObjID obj, eObjNotifyMsg msg, void *data);
typedef int tObjListenerHandle;

typedef struct sObjListenerDesc {
    ObjListenerFunc func;
    void *data;
} sObjListenerDesc;

// Whether an object belongs to a sub-partition.
typedef struct sObjPartitionFilter sObjPartitionFilter;
typedef int (*ObjPartitionFilterFunc)(ObjID obj, const sObjPartitionFilter *filter);
struct sObjPartitionFilter {
    ObjPartitionFilterFunc func;
    void *data;
};

// The object system's built-in properties (GetCoreProperty).
typedef ulong eObjSysProperty;
enum {
    kSymNameProperty = 0,
    kTransienceProperty = 1,
    kImmobilityProperty = 2
};

#endif
