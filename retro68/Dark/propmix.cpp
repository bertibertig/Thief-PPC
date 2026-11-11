// Thief PPC: src\object\propmix.cpp: the concrete/abstract store.

#include "propmix.h"

// Dromed.exe 0x004F69D0: the abstract store takes the concrete one's ops.
cMixedPropertyStore::cMixedPropertyStore(IPropertyStore *abstract, IPropertyStore *concrete)
{
    IDataOps *ops;

    abstract->AddRef();
    concrete->AddRef();
    m_pStores[kAbstract] = abstract;
    m_pStores[kConcrete] = concrete;
    ops = concrete->GetOps();
    if (ops != NULL) {
        abstract->SetOps(ops);
        ops->Release();
    }
}

// Dromed.exe 0x004F6A40
cMixedPropertyStore::~cMixedPropertyStore()
{
    SafeRelease(m_pStores[kAbstract]);
    SafeRelease(m_pStores[kConcrete]);
}

// Dromed.exe 0x004F6A80
const sPropertyStoreDesc *cMixedPropertyStore::Describe()
{
    static const sPropertyStoreDesc desc = { "Hybrid implementation" };
    return &desc;
}

// Dromed.exe 0x004F6A90
HRESULT cMixedPropertyStore::SetID(PropertyID id)
{
    m_pStores[kAbstract]->SetID(id);
    m_pStores[kConcrete]->SetID(id);
    return S_OK;
}

// Dromed.exe 0x004F6AC0
sDatum cMixedPropertyStore::Create(ObjID obj)
{
    return Store(obj)->Create(obj);
}

// Dromed.exe 0x004F6AF0
HRESULT cMixedPropertyStore::Delete(ObjID obj)
{
    return Store(obj)->Delete(obj);
}

// Dromed.exe 0x004F6B10
int cMixedPropertyStore::Relevant(ObjID obj)
{
    return Store(obj)->Relevant(obj);
}

// Dromed.exe 0x004F6B30
int cMixedPropertyStore::Get(ObjID obj, sDatum *value)
{
    return Store(obj)->Get(obj, value);
}

// Dromed.exe 0x004F6B60
HRESULT cMixedPropertyStore::Set(ObjID obj, sDatum value)
{
    return Store(obj)->Set(obj, value);
}

// Dromed.exe 0x004F6B90
sDatum cMixedPropertyStore::Copy(ObjID to, ObjID from)
{
    sDatum value;

    if (Get(from, &value))
        Set(to, value);
    return value;
}

// Dromed.exe 0x004F6BE0
HRESULT cMixedPropertyStore::Reset()
{
    m_pStores[kAbstract]->Reset();
    m_pStores[kConcrete]->Reset();
    return S_OK;
}

// Dromed.exe 0x004F6C00: the concrete objects first, then the abstract
// ones; next holds the store index, state[0] the store's own iterator.
HRESULT cMixedPropertyStore::IterStart(sPropertyObjIter *iter)
{
    sPropertyObjIter *sub = new sPropertyObjIter;

    iter->next = kConcrete;
    iter->state[0] = sub;
    m_pStores[kConcrete]->IterStart(sub);
    return S_OK;
}

// Dromed.exe 0x004F6C30
int cMixedPropertyStore::IterNext(sPropertyObjIter *iter, ObjID *obj, sDatum *value)
{
    sPropertyObjIter *sub = (sPropertyObjIter *)iter->state[0];

    if (m_pStores[iter->next]->IterNext(sub, obj, value))
        return TRUE;
    if (iter->next != kConcrete)
        return FALSE;
    iter->next = kAbstract;
    m_pStores[kConcrete]->IterStop(sub);
    m_pStores[kAbstract]->IterStart(sub);
    return m_pStores[kAbstract]->IterNext(sub, obj, value);
}

// Dromed.exe 0x004F6CB0
HRESULT cMixedPropertyStore::IterStop(sPropertyObjIter *iter)
{
    delete (sPropertyObjIter *)iter->state[0];
    iter->state[0] = NULL;
    return S_OK;
}

// Dromed.exe 0x004F6CD0
int cMixedPropertyStore::GetCopy(ObjID obj, sDatum *value)
{
    return Store(obj)->GetCopy(obj, value);
}

// Dromed.exe 0x004F6D00
HRESULT cMixedPropertyStore::ReleaseCopy(ObjID obj, sDatum value)
{
    return Store(obj)->ReleaseCopy(obj, value);
}

// Dromed.exe 0x004F6D30
int cMixedPropertyStore::WriteVersion()
{
    return m_pStores[kConcrete]->WriteVersion();
}

// Dromed.exe 0x004F6D40
HRESULT cMixedPropertyStore::WriteObj(ObjID obj, IDataOpsFile *file)
{
    return Store(obj)->WriteObj(obj, file);
}

// Dromed.exe 0x004F6D70
HRESULT cMixedPropertyStore::ReadObj(ObjID obj, IDataOpsFile *file, int version)
{
    return Store(obj)->ReadObj(obj, file, version);
}

// Dromed.exe 0x004F6DA0
IDataOps *cMixedPropertyStore::GetOps()
{
    return m_pStores[kConcrete]->GetOps();
}

// Dromed.exe 0x004F6DB0
HRESULT cMixedPropertyStore::SetOps(IDataOps *ops)
{
    m_pStores[kAbstract]->SetOps(ops);
    m_pStores[kConcrete]->SetOps(ops);
    return S_OK;
}
