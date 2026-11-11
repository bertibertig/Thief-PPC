// Thief PPC: src\object\propimp.h: the implementation every property
// shares. cPropertyBase keeps the description, the listeners and the
// constraints; cStoredProperty adds the store and the two traits a
// property is inherited through. Offsets are those of 1.37's
// cStoredProperty (at +8 in the property objects).
#ifndef PROPIMP_H
#define PROPIMP_H

#include "dynarray.h"
#include "property.h"
#include "propstor.h"
#include "tagfile.h"
#include "trait.h"

class cPropertyBase {
public:
    cPropertyBase(const sPropertyDesc *desc);
    virtual ~cPropertyBase();

    void Notify(ePropertyNotifyMsg msg, PropNotifyData data);
    PropListenerHandle Listen(PropertyListenMsgSet interests, PropertyListenFunc func, PropListenerData data);
    void Unlisten(PropListenerHandle handle);
    void CallListeners(ePropertyListenMsg msg, ObjID obj, sDatum value, ObjID donor);

    void CompileConstraints();
    void EnforceRequirements(ObjID obj);
    void EnforceImplications(ObjID obj);

    // Slot 1: what the property does itself before its listeners hear
    // of a change.
    virtual void OnListenMsg(ePropertyListenMsg msg, ObjID obj, uPropListenerValue value) {}

protected:
    struct sListener {
        PropertyListenMsgSet interests;
        PropertyListenFunc func;
        PropListenerData data;
        PropListenerHandle handle;
    };

    sPropertyDesc m_Desc;                  // +0x04
    PropertyID m_ID;                       // +0x34
    cDynArray<sListener> m_Listeners;      // +0x38
    cDynArray<PropertyID> m_Implied;       // +0x40, kPropertyAutoCreate
    cDynArray<PropertyID> m_Required;      // +0x44, kPropertyRequires
};

class cStoredProperty : public cPropertyBase {
public:
    cStoredProperty(const sPropertyDesc *desc, IPropertyStore *store);
    virtual ~cStoredProperty();

    HRESULT QI(IUnknown *outer, REFIID id, void **ppObject);

    void Notify(ePropertyNotifyMsg msg, PropNotifyData data);
    PropListenerHandle Listen(PropertyListenMsgSet interests, PropertyListenFunc func, PropListenerData data);

    HRESULT Create(ObjID obj);
    HRESULT Copy(ObjID to, ObjID from);
    HRESULT Set(ObjID obj, sDatum value);
    int Touch(ObjID obj, sDatum *value);
    HRESULT Delete(ObjID obj);
    ObjID GetDonor(ObjID obj);

    void SetStore(IPropertyStore *store);
    void SetRebuildConcretes(int on);

    virtual void OnListenMsg(ePropertyListenMsg msg, ObjID obj, uPropListenerValue value);
    // Slot 2: told about each concrete object a rebuild reaches (no-op).
    virtual void RebuildConcrete(ObjID obj, int relevant, sDatum value, ObjID donor) {}

protected:
    void CallListeners(ePropertyListenMsg msg, ObjID obj, sDatum value, ObjID donor);
    void InitTraits();
    void RebuildOneConcrete(ObjID obj);
    void RebuildConcretes(ObjID obj);
    static void RebuildHierarchyListener(const sHierarchyMsg *msg, void *data);
    static int PropTraitPred(ObjID obj, void *data);

    // propsave.cpp
    void Save(ITagFile *file, ulong msg);
    void Load(ITagFile *file, ulong msg);
    void write_obj(ObjID obj, IDataOpsFile *file, ulong msg);
    void read_obj(IDataOpsFile *file, ulong msg, int version);

    enum {
        kListeningToHierarchy = 0x01,
        kRebuildConcretes = 0x02
    };

    IPropertyStore *m_pStore;              // +0x48
    ITrait *m_pDonors;                     // +0x4C, GetDonor (uninherited for kPropertyNoInherit)
    ITrait *m_pExemplars;                  // +0x50, always inherited
    ulong m_Flags;                         // +0x54
};

// property.cpp: a store wrapped for the description's flags (a mixed
// store for kPropertyConcrete), with a reference added.
IPropertyStore *PropStoreForFlags(IPropertyStore *store, ePropertyFlags flags);

#endif
