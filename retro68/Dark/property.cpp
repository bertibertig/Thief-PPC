// Thief PPC: src\object\property.cpp: cPropertyBase and cStoredProperty,
// the parts every property shares.
//
// Left out: the per-property time statistics (IPropertyStats, +0x5C and
// +0x60, editor only), the editor hook (CreateEditor) and the crash
// report's "blame" names (PropBlameName, the blame_properties config
// variable).

#include "propimp.h"

#include "appagg.h"
#include "iobjsys.h"
#include "propman.h"
#include "propmix.h"
#include "traitman.h"

// Dromed.exe 0x007E0C84: handles count up from 0.
static PropListenerHandle gNextHandle;
// The property manager, looked up on first use (Dromed.exe 0x007E0CA8).
static IPropertyManager *pPropMan;

static IPropertyManager *PropMan()
{
    if (pPropMan == NULL)
        pPropMan = AppGetObj(IPropertyManager);
    return pPropMan;
}

// Dromed.exe 0x004F1C70
IProperty *GetPropertyNamed(const char *name)
{
    if (PropMan() == NULL)
        return NULL;
    return pPropMan->GetPropertyNamed(name);
}

// Dromed.exe 0x004F1C10
IPropertyStore *PropStoreForFlags(IPropertyStore *store, ePropertyFlags flags)
{
    IPropertyStore *abstract, *mixed;

    if (store == NULL)
        return NULL;
    if ((flags & kPropertyConcrete) == 0) {
        store->AddRef();
        return store;
    }
    abstract = CreateGenericPropertyStore(kPropertyImplSparseHash, NULL);
    mixed = new cMixedPropertyStore(abstract, store);
    abstract->Release();
    return mixed;
}

// Dromed.exe 0x004F0C50
cPropertyBase::cPropertyBase(const sPropertyDesc *desc) : m_Desc(*desc), m_ID(PROPID_NULL)
{
    CompileConstraints();
}

// Dromed.exe 0x004F0D70
cPropertyBase::~cPropertyBase()
{
}

// Dromed.exe 0x004F0EE0: the constraints name properties, which may only
// exist after a load.
void cPropertyBase::Notify(ePropertyNotifyMsg msg, PropNotifyData)
{
    msg = NOTIFY_MSG(msg);
    if (msg == kObjNotifyDefault || msg == kObjNotifyPostLoad)
        CompileConstraints();
}

// Dromed.exe 0x004F10B0
PropListenerHandle cPropertyBase::Listen(PropertyListenMsgSet interests, PropertyListenFunc func,
                                         PropListenerData data)
{
    sListener listener;

    listener.interests = interests;
    listener.func = func;
    listener.data = data;
    listener.handle = gNextHandle++;
    return m_Listeners[m_Listeners.Append(listener)].handle;
}

// Dromed.exe 0x004F1150
void cPropertyBase::Unlisten(PropListenerHandle handle)
{
    uint i;

    for (i = 0; i < m_Listeners.Size(); ++i) {
        if (m_Listeners[i].handle == handle) {
            m_Listeners.DeleteItem(i);
            return;
        }
    }
}

// Dromed.exe 0x004F1260: the property itself first, then the listeners
// interested in any of msg's bits, in the order they listened.
void cPropertyBase::CallListeners(ePropertyListenMsg msg, ObjID obj, sDatum value, ObjID donor)
{
    sPropertyListenMsg message;
    uint i;

    message.value.ptrval = value.value;
    OnListenMsg(msg, obj, message.value);
    message.type = msg;
    message.property = m_ID;
    message.obj = obj;
    message.donor = donor;
    for (i = 0; i < m_Listeners.Size(); ++i) {
        if (m_Listeners[i].interests & msg)
            m_Listeners[i].func(&message, m_Listeners[i].data);
    }
}

// Dromed.exe 0x004F17A0: the IDs of the properties the constraints name
// (PROPID_NULL for one that does not exist yet).
void cPropertyBase::CompileConstraints()
{
    const sPropertyConstraint *constraint;
    IProperty *prop;

    m_Implied.SetSize(0);
    m_Required.SetSize(0);
    if (m_Desc.constraints == NULL)
        return;
    for (constraint = m_Desc.constraints; constraint->kind != kPropertyNullConstraint; ++constraint) {
        prop = PropMan()->GetPropertyNamed(constraint->against);
        if (constraint->kind == kPropertyRequires)
            m_Required.Append(prop->GetID());
        else if (constraint->kind == kPropertyAutoCreate)
            m_Implied.Append(prop->GetID());
        SafeRelease(prop);
    }
}

// Dromed.exe 0x004F1970: the required properties are made first.
void cPropertyBase::EnforceRequirements(ObjID obj)
{
    IProperty *prop;
    uint i;

    for (i = 0; i < m_Required.Size(); ++i) {
        prop = PropMan()->GetProperty(m_Required[i]);
        if (!prop->IsRelevant(obj))
            prop->Create(obj);
        SafeRelease(prop);
    }
}

// Dromed.exe 0x004F19F0: the implied properties are made after.
void cPropertyBase::EnforceImplications(ObjID obj)
{
    IProperty *prop;
    uint i;

    for (i = 0; i < m_Implied.Size(); ++i) {
        prop = PropMan()->GetProperty(m_Implied[i]);
        if (!prop->IsSimplyRelevant(obj))
            prop->Create(obj);
        SafeRelease(prop);
    }
}

// Dromed.exe 0x004F0CB0: the property manager gives the ID later
// (cProperty's constructor).
cStoredProperty::cStoredProperty(const sPropertyDesc *desc, IPropertyStore *store)
    : cPropertyBase(desc), m_pStore(PropStoreForFlags(store, desc->flags)), m_pDonors(NULL), m_pExemplars(NULL),
      m_Flags(0)
{
    InitTraits();
}

// Dromed.exe 0x004F0E40: the store goes with the property, whatever else
// still holds it.
cStoredProperty::~cStoredProperty()
{
    if (m_pStore != NULL) {
        m_pStore->Reset();
        while (m_pStore->Release() != 0) {
        }
    }
    m_pStore = NULL;
    SafeRelease(m_pDonors);
    SafeRelease(m_pExemplars);
}

// Dromed.exe 0x004F0B20: ITrait gives the donor trait, IProperty and
// IUnknown the outer object.
HRESULT cStoredProperty::QI(IUnknown *outer, REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_ITrait)) {
        *ppObject = m_pDonors;
        m_pDonors->AddRef();
        return S_OK;
    }
    if (IsEqualGUID(id, &IID_IProperty) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = outer;
        outer->AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x004F0F00
void cStoredProperty::Notify(ePropertyNotifyMsg msg, PropNotifyData data)
{
    sPropertyObjIter iter;
    ObjID obj, donor;
    sDatum value;

    cPropertyBase::Notify(msg, data);
    switch (NOTIFY_MSG(msg)) {
    case kObjNotifyDelete:
        Delete((ObjID)(long)data);
        break;
    case kObjNotifyBeginCreate:
        obj = (ObjID)(long)data;
        if ((m_Desc.flags & kPropertyInstantiate) && OBJ_IS_CONCRETE(obj)) {
            donor = m_pExemplars->GetDonor(obj);
            if (donor != OBJ_NULL)
                Copy(obj, donor);
        }
        break;
    case kObjNotifyReset:
        m_pStore->Reset();
        break;
    case kObjNotifyLoad:
        Load((ITagFile *)data, msg);
        break;
    case kObjNotifySave:
        Save((ITagFile *)data, msg);
        break;
    case kObjNotifyDefault:
    case kObjNotifyPostLoad:
        // Every value is announced again, with the load bit.
        m_pStore->IterStart(&iter);
        while (m_pStore->IterNext(&iter, &obj, &value)) {
            EnforceRequirements(obj);
            CallListeners(kListenPropLoad | kListenPropSet | kListenPropModify, obj, value, OBJ_NULL);
            EnforceImplications(obj);
        }
        m_pStore->IterStop(&iter);
        break;
    }
}

// Dromed.exe 0x004F1230
PropListenerHandle cStoredProperty::Listen(PropertyListenMsgSet interests, PropertyListenFunc func,
                                           PropListenerData data)
{
    if (interests & (kListenPropRebuildConcrete | kListenPropRebuildConcreteRelevant))
        SetRebuildConcretes(TRUE);
    return cPropertyBase::Listen(interests, func, data);
}

// Dromed.exe 0x004F1300: a value that appears or goes away changes what
// the objects below inherit.
void cStoredProperty::CallListeners(ePropertyListenMsg msg, ObjID obj, sDatum value, ObjID donor)
{
    if ((msg & (kListenPropSet | kListenPropUnset)) && !(msg & kListenPropLoad)) {
        m_pDonors->Touch(obj);
        if (m_pExemplars != m_pDonors)
            m_pExemplars->Touch(obj);
    }
    cPropertyBase::CallListeners(msg, obj, value, donor);
}

// Dromed.exe 0x004F1350: a new value is a copy of the exemplar's when
// there is one.
HRESULT cStoredProperty::Create(ObjID obj)
{
    ePropertyListenMsg msg = kListenPropSet;
    ObjID exemplar;
    sDatum value;

    if (m_pStore->Relevant(obj))
        return S_FALSE;
    EnforceRequirements(obj);
    exemplar = m_pExemplars->GetDonor(obj);
    if (exemplar == OBJ_NULL) {
        value = m_pStore->Create(obj);
    } else {
        value = m_pStore->Copy(obj, exemplar);
        msg = kListenPropModify | kListenPropSet;
    }
    CallListeners(msg, obj, value, OBJ_NULL);
    EnforceImplications(obj);
    return S_OK;
}

// Dromed.exe 0x004F1410: from's own value or its donor's.
HRESULT cStoredProperty::Copy(ObjID to, ObjID from)
{
    ePropertyListenMsg msg = kListenPropModify;
    sDatum value;

    if (from == OBJ_NULL)
        return S_FALSE;
    if (!m_pStore->Relevant(from))
        from = GetDonor(from);
    if (from == OBJ_NULL)
        return S_FALSE;
    if (!m_pStore->Relevant(to)) {
        EnforceRequirements(to);
        value = m_pStore->Copy(to, from);
        EnforceImplications(to);
        msg = kListenPropModify | kListenPropSet;
    } else {
        value = m_pStore->Copy(to, from);
    }
    CallListeners(msg, to, value, OBJ_NULL);
    return S_OK;
}

// Dromed.exe 0x004F14D0
HRESULT cStoredProperty::Set(ObjID obj, sDatum value)
{
    HRESULT result = m_pStore->Set(obj, value);

    CallListeners(result == S_OK ? kListenPropModify | kListenPropSet : kListenPropModify, obj, value, OBJ_NULL);
    return result;
}

// Dromed.exe 0x004F1530: announces a change made in place; without a
// value, only if the object has one.
int cStoredProperty::Touch(ObjID obj, sDatum *value)
{
    sDatum stored;

    if (value == NULL) {
        value = &stored;
        if (!m_pStore->Get(obj, &stored))
            return FALSE;
    }
    CallListeners(kListenPropModify, obj, *value, OBJ_NULL);
    return TRUE;
}

// Dromed.exe 0x004F1590: the listeners hear of it while the value still
// exists.
HRESULT cStoredProperty::Delete(ObjID obj)
{
    HRESULT result;
    sDatum value;

    if (!m_pStore->Get(obj, &value))
        return S_FALSE;
    CallListeners(kListenPropUnset, obj, value, OBJ_NULL);
    result = m_pStore->Delete(obj);
    if (m_Flags & kRebuildConcretes)
        RebuildConcretes(obj);
    return result;
}

// Dromed.exe 0x004F1610
ObjID cStoredProperty::GetDonor(ObjID obj)
{
    return m_pDonors->GetDonor(obj);
}

// Dromed.exe 0x004F1630
void cStoredProperty::SetStore(IPropertyStore *store)
{
    SafeRelease(m_pStore);
    if (store == NULL)
        return;
    store->AddRef();
    m_pStore = PropStoreForFlags(store, m_Desc.flags);
    m_pStore->SetID(m_ID);
    store->Release();
}

// Dromed.exe 0x004F16D0: the property's current store.
int cStoredProperty::PropTraitPred(ObjID obj, void *data)
{
    return ((cStoredProperty *)data)->m_pStore->Relevant(obj);
}

// Dromed.exe 0x004F16F0: one trait for both uses, or for kPropertyNoInherit
// an inherited exemplar trait and an uninherited donor trait.
void cStoredProperty::InitTraits()
{
    ITraitManager *traitMan = AppGetObj(ITraitManager);
    sTraitPredicate pred;
    sTraitDesc desc;

    memset(&desc, 0, sizeof(desc));
    strncpy(desc.name, m_Desc.name, sizeof(m_Desc.name));
    desc.name[sizeof(m_Desc.name)] = '\0';
    pred.func = PropTraitPred;
    pred.data = this;
    if (m_Desc.flags & kPropertyNoCache)
        desc.flags |= kTraitUncached;
    if (m_Desc.flags & kPropertyNoInherit) {
        m_pExemplars = traitMan->CreateTrait(&desc, &pred);
        desc.flags |= kTraitUninherited;
        m_pDonors = traitMan->CreateTrait(&desc, &pred);
    } else {
        m_pExemplars = traitMan->CreateTrait(&desc, &pred);
        m_pDonors = m_pExemplars;
        m_pDonors->AddRef();
    }
    SafeRelease(traitMan);
}

// Dromed.exe 0x004F1A70
void cStoredProperty::SetRebuildConcretes(int on)
{
    ITraitManager *traitMan;

    if (!on) {
        m_Flags &= ~kRebuildConcretes;
        return;
    }
    m_Flags |= kRebuildConcretes;
    if (m_Flags & kListeningToHierarchy)
        return;
    traitMan = AppGetObj(ITraitManager);
    traitMan->Listen(RebuildHierarchyListener, this);
    m_Flags |= kListeningToHierarchy;
    SafeRelease(traitMan);
}

// Dromed.exe 0x004F1AD0: what a concrete object now has, its own value or
// its donor's.
void cStoredProperty::RebuildOneConcrete(ObjID obj)
{
    sDatum value;
    ObjID donor = obj;
    int relevant = m_pStore->Get(obj, &value);

    if (!relevant) {
        donor = m_pDonors->GetDonor(obj);
        relevant = m_pStore->Get(donor, &value);
    }
    CallListeners(relevant ? kListenPropRebuildConcrete | kListenPropRebuildConcreteRelevant
                           : kListenPropRebuildConcrete,
                  obj, value, donor);
    RebuildConcrete(obj, relevant, value, donor);
}

// Dromed.exe 0x004F1B50: obj (if concrete) and every concrete heir.
void cStoredProperty::RebuildConcretes(ObjID obj)
{
    IObjectQuery *query;

    if (OBJ_IS_CONCRETE(obj))
        RebuildOneConcrete(obj);
    query = m_pDonors->GetAllHeirs(obj, kObjectConcrete);
    while (!query->Done()) {
        RebuildOneConcrete(query->Object());
        query->Next();
    }
    SafeRelease(query);
}

// Dromed.exe 0x004F1BB0
void cStoredProperty::RebuildHierarchyListener(const sHierarchyMsg *msg, void *data)
{
    cStoredProperty *prop = (cStoredProperty *)data;

    if ((prop->m_Flags & kRebuildConcretes) && prop->m_pExemplars->PossessedBy(msg->donor))
        prop->RebuildConcretes(msg->obj);
}

// Dromed.exe 0x004F1BF0
void cStoredProperty::OnListenMsg(ePropertyListenMsg msg, ObjID obj, uPropListenerValue)
{
    if ((m_Flags & kRebuildConcretes) && (msg & (kListenPropModify | kListenPropSet)))
        RebuildConcretes(obj);
}
