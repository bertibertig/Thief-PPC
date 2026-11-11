// Thief PPC: src\object\propman.cpp: the property manager. It owns every
// property: an array indexed by PropertyID (the null property at 0 and in
// the slots of deleted ones) and a caseless name table. Notify walks the
// properties in an order where each comes after the ones it requires.
//
// Left out: the ordering constraint after the property editor's interface
// (0x0068DA40, which cStoredProperty::CreateEditor asks), and tm_init_win32
// / tm_close_win32 around Init/End (the port's timer needs no setup).

#include "propman.h"

#include "aggmemb.h"
#include "appagg.h"
#include "dynarray.h"
#include "hashpp.h"
#include "hashset.h"
#include "propnull.h"
#include "propsprs.h"

IPropertyManager *PropertyManager();

// The properties by name (cPropertyManager::cPropertyTable, 101 buckets).
class cPropertyTable : public cHashSet<IProperty *, const char *, cCaselessStringHashFunctions> {
public:
    cPropertyTable() : cHashSet<IProperty *, const char *, cCaselessStringHashFunctions>(101) {}

protected:
    // Dromed.exe 0x004F6140
    virtual tHashSetKey GetKey(tHashSetNode node) const { return (tHashSetKey)((IProperty *)node)->Describe()->name; }
};

class cPropertyManager : public IPropertyManager {
public:
    cPropertyManager(IUnknown *outer);
    virtual ~cPropertyManager() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual IProperty *GetProperty(PropertyID id);
    virtual IProperty *GetPropertyNamed(const char *name);
    virtual HRESULT Notify(ePropertyNotifyMsg msg, PropNotifyData data);
    virtual HRESULT BeginIter(sPropertyIter *iter);
    virtual IProperty *NextIter(sPropertyIter *iter);
    virtual int AddProperty(IProperty *prop, PropertyID *id);
    virtual int DelProperty(IProperty *prop);

private:
    HRESULT Init();
    HRESULT End();
    int AddPropertyBase(IProperty *prop);
    IProperty *ByName(const char *name) const;
    IProperty *ByID(PropertyID id) const;
    void Sort();
    void ExpandNode(PropertyID id, uchar *visited);

    static HRESULT ControlInit(void *man) { return ((cPropertyManager *)man)->Init(); }
    static HRESULT ControlEnd(void *man) { return ((cPropertyManager *)man)->End(); }
    // Dromed.exe 0x004F6000
    static HRESULT ControlRelease(void *man)
    {
        delete (cPropertyManager *)man;
        return S_OK;
    }

    IUnknown *m_pOuter;                // +0x04
    cPropertyTable m_Table;            // +0x14
    cDynArray<IProperty *> m_Props;    // +0x28, by ID
    cDynArray<PropertyID> m_Order;     // +0x30, Notify's order
    IProperty *m_pNull;                // +0x38
    int m_bSorted;                     // +0x3C
};

// Dromed.exe 0x004F6030: the null property takes ID 0, so real IDs start
// at 1.
cPropertyManager::cPropertyManager(IUnknown *outer) : m_pOuter(outer), m_pNull(new cNullProperty), m_bSorted(FALSE)
{
    sAggAddInfo info;

    m_Props.Append(m_pNull);
    if (outer != NULL) {
        info.pID = &IID_IPropertyManager;
        info.pszName = "IID_IPropertyManager";
        info.pAggregated = this;
        info.pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, ControlInit, ControlEnd, NULL);
        info.controlPriority = 0x4000;
        info.pControlConstraints = NULL;
        AddToAggregate(outer, &info, 1);
        info.pControl->Release();
    }
}

// Dromed.exe 0x004F61B0: the table the sparse-hash stores share.
HRESULT cPropertyManager::Init()
{
    cObjPropDatumHashTable::DB = new cObjPropDatumHashTable(kHashDefaultSize);
    return S_OK;
}

// Dromed.exe 0x004F6210: every property goes, whatever else holds it.
HRESULT cPropertyManager::End()
{
    IProperty *prop;
    uint i;

    for (i = 1; i < m_Props.Size(); ++i) {
        prop = m_Props[i];
        if (prop == NULL || prop == m_pNull)
            continue;
        prop->AddRef();
        DelProperty(prop);
        while (prop->Release() > 0) {
        }
    }
    while (m_pNull->Release() > 0) {
    }
    m_pNull = NULL;
    delete cObjPropDatumHashTable::DB;
    cObjPropDatumHashTable::DB = NULL;
    return S_OK;
}

// Dromed.exe 0x004F6300: names are unique.
int cPropertyManager::AddPropertyBase(IProperty *prop)
{
    const char *name = prop->Describe()->name;

    if (m_Table.Search(name) != NULL) {
        CriticalMsg(LogFmt("Duplicate Property %s\n", name), "r:\\prj\\campatch\\skup\\campatch\\src\\propman.cpp",
                    0x78);
        return FALSE;
    }
    m_Table.Insert(prop);
    prop->AddRef();
    return TRUE;
}

// Dromed.exe 0x004F63C0
int cPropertyManager::AddProperty(IProperty *prop, PropertyID *id)
{
    if (!AddPropertyBase(prop))
        return FALSE;
    *id = m_Props.Append(prop);
    m_bSorted = FALSE;
    return TRUE;
}

// Dromed.exe 0x004F6430: the slot keeps the null property, so the other
// IDs stay.
int cPropertyManager::DelProperty(IProperty *prop)
{
    PropertyID id;

    if (m_Table.RemoveByKey(prop->Describe()->name) == NULL)
        return FALSE;
    id = prop->GetID();
    m_Props[id] = m_pNull;
    m_pNull->AddRef();
    prop->Release();
    return TRUE;
}

// Dromed.exe 0x004F6540
IProperty *cPropertyManager::ByName(const char *name) const
{
    IProperty *prop = m_Table.Search(name);

    return prop != NULL ? prop : m_pNull;
}

// Dromed.exe 0x004F65B0
IProperty *cPropertyManager::ByID(PropertyID id) const
{
    if (id < 0 || (uint)id >= m_Props.Size())
        return m_pNull;
    return m_Props[id];
}

// Dromed.exe 0x004F6600
IProperty *cPropertyManager::GetPropertyNamed(const char *name)
{
    IProperty *prop = ByName(name);

    prop->AddRef();
    return prop;
}

// Dromed.exe 0x004F6620
IProperty *cPropertyManager::GetProperty(PropertyID id)
{
    IProperty *prop = ByID(id);

    prop->AddRef();
    return prop;
}

// Dromed.exe 0x004F6770 (ConstrainedPropertySorter::ExpandNode): the
// properties id requires first, then id.
void cPropertyManager::ExpandNode(PropertyID id, uchar *visited)
{
    const sPropertyConstraint *constraint;
    IProperty *prop, *required;

    if (visited[id])
        return;
    visited[id] = TRUE;
    prop = PropertyManager()->GetProperty(id);
    constraint = prop->Describe()->constraints;
    if (constraint != NULL) {
        for (; constraint->kind != kPropertyNullConstraint; ++constraint) {
            if (constraint->kind != kPropertyRequires)
                continue;
            required = PropertyManager()->GetPropertyNamed(constraint->against);
            if (required->GetID() != PROPID_NULL)
                ExpandNode(required->GetID(), visited);
            SafeRelease(required);
        }
    }
    m_Order.Append(id);
    SafeRelease(prop);
}

// Dromed.exe 0x004F68C0 and 0x004F6860 (DoSort): depth first, in ID order.
void cPropertyManager::Sort()
{
    uchar *visited = (uchar *)malloc(m_Props.Size());
    PropertyID id;
    uint i;

    m_Order.SetEmpty();
    memset(visited, 0, m_Props.Size());
    for (i = 0; i < m_Props.Size(); ++i) {
        id = m_Props[i]->GetID();
        if (id != PROPID_NULL)
            ExpandNode(id, visited);
    }
    free(visited);
}

// Dromed.exe 0x004F6640
HRESULT cPropertyManager::BeginIter(sPropertyIter *iter)
{
    if (!m_bSorted) {
        Sort();
        m_bSorted = TRUE;
    }
    iter->id = 0;
    return S_OK;
}

// Dromed.exe 0x004F6680
IProperty *cPropertyManager::NextIter(sPropertyIter *iter)
{
    PropertyID index = iter->id;
    IProperty *prop;

    if (index < 0)
        return NULL;
    if ((uint)index >= m_Order.Size()) {
        iter->id = -1;
        return NULL;
    }
    iter->id = index + 1;
    prop = m_Props[m_Order[index]];
    prop->AddRef();
    return prop;
}

// Dromed.exe 0x004F6710
HRESULT cPropertyManager::Notify(ePropertyNotifyMsg msg, PropNotifyData data)
{
    sPropertyIter iter;
    IProperty *prop;

    BeginIter(&iter);
    while ((prop = NextIter(&iter)) != NULL) {
        prop->Notify(msg, data);
        SafeRelease(prop);
    }
    return S_OK;
}

// Dromed.exe 0x004F6960
HRESULT PropertyManagerCreate()
{
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);

    return new cPropertyManager(outer) != NULL ? S_OK : E_FAIL;
}
