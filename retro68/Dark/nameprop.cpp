// Thief PPC: src\object\nameprop.cpp: a string property that also finds
// the object by its value (the object system's SymName). The table points
// to the stored texts, caseless. A name another object already has is
// replaced by "Object#<id>".

#include "strprop.h"

#include "hashpp.h"

typedef cHashTable<const char *, ObjID, cCaselessStringHashFunctions> cNameTable;

class cInvStringProp : public cStringPropertyExtensions<IInvStringProperty, &IID_IInvStringProperty> {
    typedef cStringPropertyExtensions<IInvStringProperty, &IID_IInvStringProperty> cParent;

public:
    cInvStringProp(const sPropertyDesc *desc, IPropertyStore *store) : cParent(desc, store), m_Table(kHashDefaultSize)
    {
    }

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual int GetObj(const char *value, ObjID *obj);
    virtual HRESULT Set(ObjID obj, const char *value);
    virtual void Notify(ePropertyNotifyMsg msg, PropNotifyData data);
    virtual void OnListenMsg(ePropertyListenMsg msg, ObjID obj, uPropListenerValue value);

private:
    // 1.37 overwrites key and value of an entry it finds; the key then
    // points to the newest text.
    void SetName(const char *name, ObjID obj)
    {
        m_Table.Delete(name);
        m_Table.Insert(name, obj);
    }

    cNameTable m_Table; // +0xBC
};

// Dromed.exe 0x004F7A30: also a string property and a store. 1.37 hands
// out a delegating store (+0xAC) whose references are the property's; the
// port hands out the store itself.
HRESULT cInvStringProp::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IStringProperty)) {
        *ppObject = (IStringProperty *)this;
        AddRef();
        return S_OK;
    }
    if (IsEqualGUID(id, &IID_IInvStringProperty)) {
        *ppObject = (IInvStringProperty *)this;
        AddRef();
        return S_OK;
    }
    if (IsEqualGUID(id, &IID_IPropertyStore)) {
        *ppObject = m_pStore;
        m_pStore->AddRef();
        return S_OK;
    }
    return cStoredProperty::QI((IInvStringProperty *)this, id, ppObject);
}

// Dromed.exe 0x004F7AD0 (cHashTable::Lookup inlined, with its check)
int cInvStringProp::GetObj(const char *value, ObjID *obj)
{
    if (obj == NULL)
        CriticalMsg("v != NULL", "x:\\prj\\tech\\h\\hashpp.h", 0x52);
    return m_Table.Lookup(value, obj);
}

// Dromed.exe 0x004F7BC0: the old name leaves the table first.
HRESULT cInvStringProp::Set(ObjID obj, const char *value)
{
    const char *old;

    if (GetSimple(obj, &old))
        m_Table.Delete(old);
    return cParent::Set(obj, value);
}

// Dromed.exe 0x004F7CF0: the table is rebuilt from the store after a load.
void cInvStringProp::Notify(ePropertyNotifyMsg msg, PropNotifyData data)
{
    sPropertyObjIter iter;
    const char *name;
    ObjID obj;

    switch (NOTIFY_MSG(msg)) {
    case kObjNotifyReset:
        m_Table.Clear(kHashDefaultSize);
        break;
    case kObjNotifyPostLoad:
        m_Table.Clear(kHashDefaultSize);
        IterStart(&iter);
        while (IterNextValue(&iter, &obj, &name))
            SetName(name, obj);
        IterStop(&iter);
        break;
    }
    cParent::Notify(msg, data);
}

// Dromed.exe 0x004F7F30
void cInvStringProp::OnListenMsg(ePropertyListenMsg msg, ObjID obj, uPropListenerValue value)
{
    char unique[64];
    const char *name;
    ObjID other;

    if (msg & (kListenPropModify | kListenPropSet)) {
        Get(obj, &name);
        if (GetObj(name, &other) && other != obj) {
            sprintf(unique, "Object#%d", obj);
            Set(obj, unique);
        } else {
            SetName(name, obj);
        }
    }
    if (msg & kListenPropUnset)
        m_Table.Delete(((cPropString *)value.ptrval)->text);
    cStoredProperty::OnListenMsg(msg, obj, value);
}

// Dromed.exe 0x004F7910
IInvStringProperty *CreateInvStringProperty(const sPropertyDesc *desc, ePropertyImpl impl)
{
    IPropertyStore *store = CreateGenericPropertyStore(impl, NULL);
    cInvStringProp *prop = new cInvStringProp(desc, store);

    prop->SetStoreOps(StringDataOps());
    SafeRelease(store);
    return prop;
}
