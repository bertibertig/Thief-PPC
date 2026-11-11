// Thief PPC: src\object\propbase.h: the description of a property, its
// listener messages and the kinds of generic stores.
#ifndef PROPBASE_H
#define PROPBASE_H

#include "objtype.h"

typedef int PropertyID;
#define PROPID_NULL (-1)

// Description flags (sPropertyDesc +0x10).
typedef ulong ePropertyFlags;
enum {
    kPropertyNoInherit = 0x0001,        // never from metaproperties
    kPropertyDerived = 0x0002,
    kPropertyConcrete = 0x0004,         // concrete objects only (mixed store)
    kPropertyTransient = 0x0008,        // not saved
    kPropertyInstantiate = 0x0010,      // copied from the donor when an object is made
    kPropertyNoCache = 0x0020,          // trait without inheritance cache
    kPropertyNoClone = 0x0040,
    kPropertyNoEdit = 0x0080,
    kPropertySendBeginCreate = 0x0100,
    kPropertySendEndCreate = 0x0200,
    kPropertySendLoadObj = 0x0400
};

// A list of these ends with kind 0. against names another property.
typedef ulong ePropertyConstraintKind;
enum {
    kPropertyNullConstraint = 0,
    kPropertyRequires = 1,     // the other property is made first
    kPropertyAutoCreate = 2    // the other property is made after this one
};

struct sPropertyConstraint {
    ePropertyConstraintKind kind;
    const char *against;
};

typedef ulong tPropertyVersion;

// 0x30 bytes, copied into the property (cPropertyBase +0x04).
struct sPropertyDesc {
    char name[16];                            // +0x00
    ePropertyFlags flags;                     // +0x10
    const sPropertyConstraint *constraints;   // +0x14
    tPropertyVersion version;                 // +0x18, high word of the block version
    tPropertyVersion oldest;                  // +0x1C, oldest loadable (0: version)
    struct sPropertyUIData {
        const char *category;                 // +0x20
        const char *friendly_name;            // +0x24
        const char *help_text;                // +0x28
    } ui;
    ulong net_flags;                          // +0x2C
};

// Listener messages (a set of bits).
typedef ulong ePropertyListenMsg;
typedef ulong PropertyListenMsgSet;
enum {
    kListenPropModify = 0x01,
    kListenPropSet = 0x02,                    // became relevant
    kListenPropUnset = 0x04,                  // became irrelevant
    kListenPropLoad = 0x08,                   // the post-load pass
    kListenPropRebuildConcrete = 0x10,
    kListenPropRebuildConcreteRelevant = 0x20,
    kListenPropRequestFromHost = 0x40
};

union uPropListenerValue {
    void *ptrval;
    int intval;
};

struct sPropertyListenMsg {
    ePropertyListenMsg type;
    PropertyID property;
    ObjID obj;
    uPropListenerValue value;
    ObjID donor;                              // RebuildConcrete only
};

// The store's walk over its objects (state is the store's).
struct sPropertyObjIter {
    ObjID next;
    void *state[4];
};

// The generic stores (CreateGenericPropertyStore).
typedef ulong ePropertyImpl;
enum {
    kPropertyImplBoolean = 0,
    kPropertyImplLlist = 1,
    kPropertyImplHash = 2,
    kPropertyImplSparseHash = 3,
    kPropertyImplBigArray = 4,
    kPropertyImplSparse = kPropertyImplLlist,
    kPropertyImplVerySparse = kPropertyImplSparseHash,
    kPropertyImplDense = kPropertyImplHash,
    kPropertyImplVeryDense = kPropertyImplBigArray
};

// 0x24 bytes.
struct sPropertyTypeDesc {
    char type[32];
    ulong size;
};

struct sPropertyStoreDesc {
    const char *friendly_name;
};

#endif
