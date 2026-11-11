// Thief PPC: src\object\property.h, propdef.h, propface.h and nameprop.h:
// the property interfaces in DromEd 1.37's vtable order. The property
// system itself (propman, propstor, propface) is critical-path step 1.4;
// the object system uses the slots it calls (Set 0x48, Get 0x50,
// IterNextValue 0x58, GetObj 0x5C, Describe/IsSimplyRelevant/Copy).
#ifndef PROPERTY_H
#define PROPERTY_H

#include "comtools.h"
#include "objtype.h"

DECLARE_LG_GUID(IID_IProperty);
DECLARE_LG_GUID(IID_IBoolProperty);
DECLARE_LG_GUID(IID_IStringProperty);
DECLARE_LG_GUID(IID_IInvStringProperty);

typedef int PropertyID;
typedef ulong ePropertyNotifyMsg;
typedef void *PropNotifyData;
typedef int PropListenerHandle;
typedef ulong PropertyListenMsgSet;
typedef void *PropListenerData;
struct sPropertyListenMsg;
typedef void (*PropertyListenFunc)(sPropertyListenMsg *msg, PropListenerData data);
struct sPropertyTypeDesc;
struct sPropertyConstraint;

// Description flags (sPropertyDesc +0x10).
enum {
    kPropertyNoInherit = 0x01,
    kPropertyNoClone = 0x40
};

// Storage kinds of the Create*Property functions.
typedef ulong ePropertyImpl;
enum {
    kPropertyImplSparseHash = 3
};

// 0x28 bytes: Transient at 0x006A9D98 in Dromed.exe.
struct sPropertyDesc {
    char name[16];                           // +0x00
    ulong flags;                             // +0x10
    const sPropertyConstraint *constraints;  // +0x14
    int versionMajor, versionMinor;          // +0x18
    const char *uiCategory, *uiFriendlyName; // +0x20
};

// A walk over the objects that have a property (state is the store's).
struct sPropertyObjIter {
    ObjID next;
    void *state[4];
};

// Vtable slots 0x0C..0x44.
struct IProperty : public IUnknown {
    virtual const sPropertyDesc *Describe() = 0;
    virtual PropertyID GetID() = 0;
    virtual const sPropertyTypeDesc *DescribeType() = 0;
    virtual HRESULT Create(ObjID obj) = 0;
    virtual HRESULT Copy(ObjID to, ObjID from) = 0;
    virtual HRESULT Delete(ObjID obj) = 0;
    virtual int IsRelevant(ObjID obj) = 0;
    virtual int IsSimplyRelevant(ObjID obj) = 0;
    virtual int Touch(ObjID obj) = 0;
    virtual void Notify(ePropertyNotifyMsg msg, PropNotifyData data) = 0;
    virtual PropListenerHandle Listen(PropertyListenMsgSet interests, PropertyListenFunc func,
                                      PropListenerData data) = 0;
    virtual HRESULT Unlisten(PropListenerHandle handle) = 0;
    virtual void IterStart(sPropertyObjIter *iter) = 0;
    virtual int IterNext(sPropertyObjIter *iter, ObjID *next) = 0;
    virtual void IterStop(sPropertyObjIter *iter) = 0;
};

// Slots 0x48..0x58.
struct IBoolProperty : public IProperty {
    virtual HRESULT Set(ObjID obj, int value) = 0;
    virtual int TouchValue(ObjID obj, int value) = 0;
    virtual int Get(ObjID obj, int *value) = 0;
    virtual int GetSimple(ObjID obj, int *value) = 0;
    virtual int IterNextValue(sPropertyObjIter *iter, ObjID *next, int *value) = 0;
};

// Slots 0x48..0x58.
struct IStringProperty : public IProperty {
    virtual HRESULT Set(ObjID obj, const char *value) = 0;
    virtual int TouchValue(ObjID obj, const char *value) = 0;
    virtual int Get(ObjID obj, const char **value) = 0;
    virtual int GetSimple(ObjID obj, const char **value) = 0;
    virtual int IterNextValue(sPropertyObjIter *iter, ObjID *next, const char **value) = 0;
};

// A string property that also finds the object by its value (slot 0x5C).
struct IInvStringProperty : public IStringProperty {
    virtual int GetObj(const char *value, ObjID *obj) = 0;
};

// propface.cpp (Dromed.exe 0x004F1DA0).
IBoolProperty *CreateBoolProperty(const sPropertyDesc *desc, ePropertyImpl impl);

#endif
