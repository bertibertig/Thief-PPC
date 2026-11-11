// Thief PPC: src\object\property.h: the interface every property has, in
// DromEd 1.37's vtable order. The typed interfaces (Get/Set) are in
// propface.h.
#ifndef PROPERTY_H
#define PROPERTY_H

#include "comtools.h"
#include "propbase.h"

DECLARE_LG_GUID(IID_IProperty);

typedef ulong ePropertyNotifyMsg;
typedef void *PropNotifyData;
typedef int PropListenerHandle;
typedef void *PropListenerData;
typedef void (*PropertyListenFunc)(sPropertyListenMsg *msg, PropListenerData data);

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

// property.cpp: the property manager's lookups (each adds a reference).
IProperty *GetPropertyNamed(const char *name);

#endif
