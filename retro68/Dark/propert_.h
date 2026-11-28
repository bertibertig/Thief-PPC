// Thief PPC: src\object\propert_.h: the templates the properties are made
// of. cProperty<IFACE, IID> is the IProperty part (a reference count at +4,
// cStoredProperty at +8), cGenericProperty<IFACE, IID, TYPE> adds the typed
// slots 0x48..0x58.
//
// The typed slots hand the caller's TYPE storage to the store as the
// sDatum itself (TYPE is 4 bytes: int, float or a pointer), as 1.37 does.
// A store that writes the value and still reports FALSE (the bool store)
// therefore still fills in the caller's variable.
//
// Left out: the editor (CreateEditor, slot 0x64, made on the first
// Notify; flag +0xB8) and the cDelegatingPropertyStore over the store at
// +0xAC that only property subclasses outside the port's scope use.
#ifndef PROPERT__H
#define PROPERT__H

#include "propimp.h"
#include "propman.h"
#include "propstor.h"
#include "appagg.h"

// Dromed.exe 0x007E0CE0: the property manager the constructors register
// with, looked up on first use.
IPropertyManager *PropertyManager();

template <class IFACE, const GUID *IID>
class cProperty : public IFACE, public cStoredProperty {
public:
    // e.g. Dromed.exe 0x004F75D0 (IStringProperty)
    cProperty(const sPropertyDesc *desc, IPropertyStore *store) : cStoredProperty(desc, store), m_nRefs(1)
    {
        PropertyManager()->AddProperty(this, &m_ID);
        if (m_pStore != NULL)
            m_pStore->SetID(m_ID);
    }
    // e.g. Dromed.exe 0x004F84A0
    virtual ~cProperty() { PropertyManager()->DelProperty(this); }

    // e.g. Dromed.exe 0x00419550: also the store (1.37 hands out a
    // delegating store at +0xAC whose references are the property's; the
    // port hands out the store itself, as cInvStringProp does).
    virtual HRESULT QueryInterface(REFIID id, void **ppObject)
    {
        if (IsEqualGUID(id, IID)) {
            *ppObject = (IFACE *)this;
            AddRef();
            return S_OK;
        }
        if (IsEqualGUID(id, &IID_IPropertyStore) && m_pStore != NULL) {
            *ppObject = m_pStore;
            m_pStore->AddRef();
            return S_OK;
        }
        return cStoredProperty::QI((IFACE *)this, id, ppObject);
    }
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release()
    {
        if (--m_nRefs != 0)
            return m_nRefs;
        delete this;
        return 0;
    }

    // e.g. Dromed.exe 0x00524440, 0x00524450, 0x004F2720
    virtual const sPropertyDesc *Describe() { return &m_Desc; }
    virtual PropertyID GetID() { return m_ID; }
    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "Unknown", 0 };
        return &desc;
    }
    // e.g. Dromed.exe 0x005A5C10, 0x00444EB0, 0x00444E90
    virtual HRESULT Create(ObjID obj) { return cStoredProperty::Create(obj); }
    virtual HRESULT Copy(ObjID to, ObjID from) { return cStoredProperty::Copy(to, from); }
    virtual HRESULT Delete(ObjID obj) { return cStoredProperty::Delete(obj); }
    // e.g. Dromed.exe 0x005CDD40: its own value or its donor's.
    virtual int IsRelevant(ObjID obj)
    {
        if (m_pStore->Relevant(obj))
            return TRUE;
        return m_pStore->Relevant(GetDonor(obj));
    }
    // e.g. Dromed.exe 0x00444ED0, 0x00444EF0
    virtual int IsSimplyRelevant(ObjID obj) { return m_pStore->Relevant(obj); }
    virtual int Touch(ObjID obj) { return cStoredProperty::Touch(obj, NULL); }
    // e.g. Dromed.exe 0x005B3A60 (without the editor)
    virtual void Notify(ePropertyNotifyMsg msg, PropNotifyData data) { cStoredProperty::Notify(msg, data); }
    // e.g. Dromed.exe 0x00444F10, 0x00444F30
    virtual PropListenerHandle Listen(PropertyListenMsgSet interests, PropertyListenFunc func,
                                      PropListenerData data)
    {
        return cStoredProperty::Listen(interests, func, data);
    }
    virtual HRESULT Unlisten(PropListenerHandle handle)
    {
        cPropertyBase::Unlisten(handle);
        return S_OK;
    }
    // e.g. Dromed.exe 0x00448270, 0x00454AF0, 0x00448290
    virtual void IterStart(sPropertyObjIter *iter) { m_pStore->IterStart(iter); }
    virtual int IterNext(sPropertyObjIter *iter, ObjID *next)
    {
        sDatum value;

        return m_pStore->IterNext(iter, next, &value);
    }
    virtual void IterStop(sPropertyObjIter *iter) { m_pStore->IterStop(iter); }

    // What the Create functions do to the store once the property has it.
    void SetStoreOps(IDataOps *ops) { m_pStore->SetOps(ops); }

protected:
    ulong m_nRefs; // +0x04
};

// A TYPE value as the datum that holds it (the same 4 bytes).
template <class TYPE>
inline sDatum PropValueDatum(TYPE value)
{
    sDatum datum;

    memcpy(&datum.value, &value, sizeof(datum.value));
    return datum;
}

template <class IFACE, const GUID *IID, class TYPE>
class cGenericProperty : public cProperty<IFACE, IID> {
    typedef cProperty<IFACE, IID> cParent;

public:
    // e.g. Dromed.exe 0x00419430: ops (if any) go to the store as given.
    cGenericProperty(const sPropertyDesc *desc, IPropertyStore *store, IDataOps *ops = NULL)
        : cParent(desc, store)
    {
        typedef char check_size[sizeof(TYPE) == sizeof(sDatum) ? 1 : -1];
        (void)sizeof(check_size);
        if (ops != NULL)
            store->SetOps(ops);
    }

    // e.g. Dromed.exe 0x00443CC0, 0x005C4630
    virtual HRESULT Set(ObjID obj, TYPE value) { return cStoredProperty::Set(obj, PropValueDatum(value)); }
    virtual int TouchValue(ObjID obj, TYPE value)
    {
        sDatum datum = PropValueDatum(value);

        return cStoredProperty::Touch(obj, &datum);
    }
    // e.g. Dromed.exe 0x004194F0: the donor's value when obj has none.
    virtual int Get(ObjID obj, TYPE *value)
    {
        ObjID donor;
        int found = this->m_pStore->Get(obj, (sDatum *)value);

        if (!found) {
            donor = this->GetDonor(obj);
            if (donor != OBJ_NULL)
                found = this->m_pStore->Get(donor, (sDatum *)value);
        }
        return found;
    }
    // e.g. Dromed.exe 0x004C3620, 0x004C3640
    virtual int GetSimple(ObjID obj, TYPE *value) { return this->m_pStore->Get(obj, (sDatum *)value); }
    virtual int IterNextValue(sPropertyObjIter *iter, ObjID *next, TYPE *value)
    {
        return this->m_pStore->IterNext(iter, next, (sDatum *)value);
    }
};

#endif
