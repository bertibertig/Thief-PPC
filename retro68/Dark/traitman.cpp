// Thief PPC: src\object\traitman.cpp: the trait manager.

#include "traitma_.h"

#include "aggmemb.h"
#include "appagg.h"
#include "linkman.h"
#include "lnkquery.h"
#include "propman.h"
#include "trait_.h"
#include "traitlnk.h"
#include "traitnul.h"
#include "traitprp.h"

static const char kTraitManFile[] = "r:\\prj\\campatch\\skup\\campatch\\src\\traitman.cpp";

#define ROOT_ARCHETYPE_NAME "Object"
#define METAPROP_ARCHETYPE_NAME "MetaProperty"

// Dromed.exe 0x004FA490
cTraitManager::cTraitManager(IUnknown *outer)
    : m_pOuter(outer), m_pDonorType(NULL), m_pSymName(NULL), m_MetaPropArchetype(OBJ_NULL), m_pMetaProps(NULL),
      m_pObjSys(NULL), m_pCache(NULL)
{
    static const sRelativeConstraint constraints[] = { { kConstrainAfter, &IID_IPropertyManager },
                                                       { kConstrainAfter, &IID_ILinkManager },
                                                       { kConstrainAfter, &IID_IObjectSystem },
                                                       { kNullConstraint, NULL } };
    sAggAddInfo info;

    m_Traits.Append(CreateEmptyTrait());
    if (outer != NULL) {
        info.pID = &IID_ITraitManager;
        info.pszName = "IID_ITraitManager";
        info.pAggregated = this;
        info.pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, ControlInit, ControlEnd,
                                                      NULL);
        info.controlPriority = 0x4000;
        info.pControlConstraints = constraints;
        AddToAggregate(outer, &info, 1);
        info.pControl->Release();
    }
}

// Dromed.exe 0x004FA5A0
cTraitManager::~cTraitManager()
{
    uint i;

    for (i = 0; i < m_Traits.Size(); ++i)
        SafeRelease(m_Traits[i]);
}

// Dromed.exe 0x004FA680
HRESULT cTraitManager::Init()
{
    IPropertyManager *propMan;
    ILinkManager *linkMan;
    IProperty *prop;

    TraitPropertiesInit();
    InitTraitRelations();
    m_pObjSys = AppGetObj(IObjectSystem);
    m_pCache = AppGetObj(IDonorCache);
    propMan = AppGetObj(IPropertyManager);
    prop = propMan->GetPropertyNamed(PROP_DONOR_TYPE_NAME);
    prop->QueryInterface(&IID_IIntProperty, (void **)&m_pDonorType);
    SafeRelease(prop);
    prop = propMan->GetPropertyNamed(PROP_SYMNAME_NAME);
    prop->QueryInterface(&IID_IInvStringProperty, (void **)&m_pSymName);
    // Port: 1.37 keeps this reference.
    SafeRelease(prop);
    linkMan = AppGetObj(ILinkManager);
    m_pMetaProps = linkMan->GetRelationNamed(LINK_METAPROP_NAME);
    m_pMetaProps->Listen(kListenLinkBirth | kListenLinkPostMortem, MetaPropListener, this);
    SafeRelease(propMan);
    SafeRelease(linkMan);
    return S_OK;
}

// Dromed.exe 0x004FA740: the relation stays with the link manager.
HRESULT cTraitManager::End()
{
    SafeRelease(m_pObjSys);
    SafeRelease(m_pCache);
    SafeRelease(m_pMetaProps);
    SafeRelease(m_pDonorType);
    // Port: 1.37 keeps this reference.
    SafeRelease(m_pSymName);
    TraitPropertiesTerm();
    return S_OK;
}

// Dromed.exe 0x004FA790: S_FALSE if the name is taken (*archetype is
// then that object).
HRESULT cTraitManager::CreateBaseArchetype(const char *name, ObjID *archetype)
{
    if (m_pSymName->GetObj(name, archetype))
        return S_FALSE;
    *archetype = CreateArchetype(name, ROOT_ARCHETYPE);
    return *archetype != OBJ_NULL ? S_OK : E_FAIL;
}

// Dromed.exe 0x004FA7E0
ObjID cTraitManager::CreateArchetype(const char *name, ObjID parent)
{
    ObjID obj;

    if (m_pSymName->GetObj(name, &obj))
        return OBJ_NULL;
    obj = m_pObjSys->BeginCreate(parent, kObjectAbstract);
    if (obj == OBJ_NULL)
        return obj;
    m_pDonorType->Set(obj, kDonorArchetype);
    m_pSymName->Set(obj, name);
    m_pObjSys->EndCreate(obj);
    return obj;
}

// Dromed.exe 0x004FA850
ObjID cTraitManager::CreateConcreteArchetype(const char *name, ObjID parent)
{
    ObjID obj;

    if (m_pSymName->GetObj(name, &obj))
        return OBJ_NULL;
    obj = m_pObjSys->BeginCreate(parent, kObjectConcrete);
    if (obj == OBJ_NULL)
        return obj;
    m_pDonorType->Set(obj, kDonorArchetype);
    m_pSymName->Set(obj, name);
    m_pObjSys->EndCreate(obj);
    return obj;
}

// Dromed.exe 0x004FA8C0: the object system's part of making an object.
HRESULT cTraitManager::AddObject(ObjID obj, ObjID archetype)
{
    if (archetype == OBJ_NULL) {
        RemoveArchetypeLinks(obj, obj);
        return S_FALSE;
    }
    if (!m_pObjSys->Exists(archetype)) {
        CriticalMsg(LogFmt("Creating an object with non-existent archetype: %d", archetype), kTraitManFile, 0xBE);
        return E_FAIL;
    }
    if (!ObjIsDonor(archetype))
        CriticalMsg("Attempt to inherit from non-inheritable archetype", kTraitManFile, 0xC3);
    SetArchetype(obj, archetype);
    return S_OK;
}

// Dromed.exe 0x004FA950
HRESULT cTraitManager::RemoveObject(ObjID obj)
{
    m_pCache->Flush(obj, FLUSH_ALL_TRAITS);
    return S_OK;
}

// Dromed.exe 0x004FA970: a metaproperty's archetype is its parent.
ObjID cTraitManager::CreateMetaProperty(const char *name, ObjID parent)
{
    ObjID obj;

    if (!m_pObjSys->Exists(parent))
        CriticalMsg("Creating an object with non-existent archetype", kTraitManFile, 0xD6);
    if (!m_pObjSys->Exists(parent))
        return (ObjID)E_FAIL;
    if (m_pSymName->GetObj(name, &obj))
        return OBJ_NULL;
    obj = m_pObjSys->BeginCreate(parent, kObjectAbstract);
    m_pDonorType->Set(obj, kDonorMetaProp);
    SetArchetype(obj, parent);
    m_pSymName->Set(obj, name);
    m_pObjSys->EndCreate(obj);
    return obj;
}

// The priority steps of the special priorities.
#define DEFAULT_PRI 1024
#define DEFAULT_PRI_DELTA 8
#define HIGHER_PRIORITY(x) ((x) + DEFAULT_PRI_DELTA)
#define LOWER_PRIORITY(x) (((x) * (DEFAULT_PRI - DEFAULT_PRI_DELTA) - DEFAULT_PRI) / DEFAULT_PRI)

static tMetaPropertyPriority LinkPriority(IRelation *metaprops, sLinkSetNode *node)
{
    return *(tMetaPropertyPriority *)metaprops->GetData(node->id);
}

// Dromed.exe 0x004FAAA0 (static): a priority next to obj's highest or
// lowest link on the wanted side of the archetype, or +-1024 if there is
// none there.
static tMetaPropertyPriority ComputeNewSpecialPriority(IRelation *metaprops, ObjID obj, tMetaPropertyPriority pri)
{
    tMetaPropertyPriority def = (pri & kMPropPriorityBelowArchetype) == 0 ? DEFAULT_PRI : -DEFAULT_PRI;
    cLinkSet *links = GetObjectMetaPropLinks(obj);
    sLinkSetNode *node, *last;

    if (links == NULL || links->GetFirst() == NULL)
        return def;
    for (last = links->GetFirst(); last->next != NULL; last = last->next) {
    }
    switch (pri) {
    case kMPropHighestPriority:
        pri = LinkPriority(metaprops, links->GetFirst());
        if (pri > 0)
            return HIGHER_PRIORITY(pri);
        break;
    case kMPropLowestPriority | kMPropPriorityBelowArchetype:
        pri = LinkPriority(metaprops, last);
        if (pri < 0)
            return -HIGHER_PRIORITY(-pri);
        break;
    case kMPropHighestPriority | kMPropPriorityBelowArchetype:
        for (node = links->GetFirst(); node != NULL; node = node->next) {
            pri = LinkPriority(metaprops, node);
            if (pri < 0)
                return -LOWER_PRIORITY(-pri);
        }
        break;
    case kMPropLowestPriority:
        for (node = last; node != NULL; node = node->prev) {
            pri = LinkPriority(metaprops, node);
            if (pri > 0)
                return LOWER_PRIORITY(pri);
        }
        break;
    }
    return def;
}

// Dromed.exe 0x004FAA30: only an abstract metaproperty, and not on a
// metaproperty.
HRESULT cTraitManager::AddObjMetaPropertyPrioritized(ObjID obj, ObjID meta, tMetaPropertyPriority priority)
{
    if (!OBJ_IS_ABSTRACT(meta))
        return E_FAIL;
    if (IsMetaProperty(obj))
        return E_FAIL;
    if (priority & kMPropSpecialPriority)
        priority = ComputeNewSpecialPriority(m_pMetaProps, obj, priority);
    m_pMetaProps->AddFull(obj, meta, &priority);
    return S_OK;
}

// Dromed.exe 0x004FAC00
HRESULT cTraitManager::AddObjMetaProperty(ObjID obj, ObjID meta)
{
    return AddObjMetaPropertyPrioritized(obj, meta, kMPropHighestPriority);
}

// Dromed.exe 0x004FACD0 (static): the link of the highest or lowest
// priority on the wanted side of the archetype, or of exactly pri.
static LinkID FindPriority(ILinkQuery *query, tMetaPropertyPriority pri)
{
    int above = (pri & kMPropPriorityBelowArchetype) == 0;
    tMetaPropertyPriority most = 0, linkpri;
    LinkID best = LINKID_NULL, id;
    sLink link;

    for (; !query->Done(); query->Next()) {
        id = query->ID();
        query->Link(&link);
        linkpri = *(tMetaPropertyPriority *)query->Data();
        if ((above && linkpri < 0) || (!above && linkpri > 0))
            continue;
        switch (pri & ~kMPropPriorityBelowArchetype) {
        case kMPropHighestPriority:
            if (linkpri > most || best == LINKID_NULL) {
                most = linkpri;
                best = id;
            }
            break;
        case kMPropLowestPriority:
            if (linkpri < most || best == LINKID_NULL) {
                most = linkpri;
                best = id;
            }
            break;
        default:
            if (linkpri == pri)
                return id;
            break;
        }
    }
    return best;
}

// Dromed.exe 0x004FAC20: obj and its heirs forget their donors.
HRESULT cTraitManager::RemoveObjMetaPropertyPrioritized(ObjID obj, ObjID meta, tMetaPropertyPriority priority)
{
    ILinkQuery *query = m_pMetaProps->Query(obj, meta);
    IObjectQuery *heirs;
    LinkID id;

    if (!OBJ_IS_ABSTRACT(meta))
        CriticalMsg("OBJ_IS_ABSTRACT(meta)", kTraitManFile, 399);
    id = FindPriority(query, priority);
    SafeRelease(query);
    if (id == LINKID_NULL)
        return S_FALSE;
    m_pMetaProps->Remove(id);
    m_pCache->Flush(obj, FLUSH_ALL_TRAITS);
    heirs = Query(obj, kTraitQueryAllDescendents);
    m_pCache->FlushObjSet(heirs, FLUSH_ALL_TRAITS);
    SafeRelease(heirs);
    return S_OK;
}

// Dromed.exe 0x004FADA0
HRESULT cTraitManager::RemoveObjMetaProperty(ObjID obj, ObjID meta)
{
    return RemoveObjMetaPropertyPrioritized(obj, meta, kMPropHighestPriority);
}

// Dromed.exe 0x004FADC0
int cTraitManager::ObjHasDonorIntrinsically(ObjID obj, ObjID donor)
{
    return m_pMetaProps->AnyLinks(obj, donor);
}

// Dromed.exe 0x004FADE0
int cTraitManager::ObjHasDonor(ObjID obj, ObjID donor)
{
    IObjectQuery *query = Query(obj, kTraitQueryAllDonors);
    int found = FALSE;

    for (; !query->Done(); query->Next()) {
        if (query->Object() == donor) {
            found = TRUE;
            break;
        }
    }
    query->Release();
    return found;
}

// Dromed.exe 0x004FAE50
int cTraitManager::ObjIsDonor(ObjID donor)
{
    return m_pDonorType->IsRelevant(donor);
}

// Dromed.exe 0x004FAE70: the destination of the link with priority 0.
ObjID cTraitManager::GetArchetype(ObjID obj)
{
    ILinkQuery *query;
    ObjID archetype = OBJ_NULL;
    sLink link;

    if (obj == OBJ_NULL)
        return obj;
    query = m_pMetaProps->Query(obj, LINKOBJ_WILDCARD);
    for (; !query->Done(); query->Next()) {
        if (*(tMetaPropertyPriority *)query->Data() == 0) {
            query->Link(&link);
            archetype = link.dest;
            break;
        }
    }
    query->Release();
    return archetype;
}

// Dromed.exe 0x004FAEF0
HRESULT cTraitManager::SetArchetype(ObjID obj, ObjID archetype)
{
    if (obj == OBJ_NULL)
        return S_FALSE;
    if (archetype == OBJ_NULL)
        RemoveArchetypeLinks(obj, obj);
    else if (!RemoveArchetypeLinks(obj, archetype))
        AddArchetypeLink(obj, archetype);
    return S_OK;
}

// Dromed.exe 0x004FAF50
int cTraitManager::IsArchetype(ObjID obj)
{
    int type = -1;

    m_pDonorType->Get(obj, &type);
    return type == kDonorArchetype;
}

// Dromed.exe 0x004FAF80
int cTraitManager::IsMetaProperty(ObjID obj)
{
    int type = -1;

    m_pDonorType->Get(obj, &type);
    return type == kDonorMetaProp;
}

// Dromed.exe 0x004FAFB0: the manager keeps a reference to each trait.
ITrait *cTraitManager::CreateTrait(const sTraitDesc *desc, const sTraitPredicate *pred)
{
    ITrait *trait;

    if (desc->flags & kTraitUninherited)
        trait = new cUninheritedTrait(*desc, *pred);
    else if (desc->flags & kTraitUncached)
        trait = new cInheritedTrait(*desc, *pred);
    else
        trait = new cCachedTrait(*desc, *pred);
    m_Traits.Append(trait);
    trait->AddRef();
    return trait;
}

// Dromed.exe 0x004FB0F0: a load turns the cache off until the last
// post-load (the one without partition bits); default and post-load set up
// the root archetype and the MetaProperty archetype.
HRESULT cTraitManager::Notify(eObjNotifyMsg msg, ObjNotifyData data)
{
    IDonorCache *cache = AppGetObj(IDonorCache);
    sDonorCacheParams params;

    switch (NOTIFY_MSG(msg)) {
    case kObjNotifyDelete:
        RemoveObject((ObjID)(long)data);
        break;
    case kObjNotifyReset:
        cache->Clear();
        break;
    case kObjNotifyLoad:
        cache->GetParams(&params);
        params.flags |= kDonorCacheLoading;
        cache->SetParams(&params);
        break;
    case kObjNotifyDefault:
    case kObjNotifyPostLoad:
        m_pDonorType->Set(ROOT_ARCHETYPE, kDonorArchetype);
        m_pSymName->Set(ROOT_ARCHETYPE, ROOT_ARCHETYPE_NAME);
        CreateBaseArchetype(METAPROP_ARCHETYPE_NAME, &m_MetaPropArchetype);
        m_pDonorType->Set(m_MetaPropArchetype, kDonorMetaProp);
        SetArchetype(m_MetaPropArchetype, OBJ_NULL);
        if (msg == NOTIFY_MSG(msg)) {
            cache->GetParams(&params);
            params.flags &= ~kDonorCacheLoading;
            cache->SetParams(&params);
        }
        break;
    }
    SafeRelease(cache);
    return S_OK;
}

// Dromed.exe 0x004FB210
HRESULT cTraitManager::Listen(HierarchyListenFunc func, HierarchyListenerData data)
{
    sListener listener;

    listener.func = func;
    listener.data = data;
    m_Listeners.Append(listener);
    return S_OK;
}

// Dromed.exe 0x004FB260: obj and its heirs forget their donors, then the
// listeners hear of the change.
void cTraitManager::SendListenMessage(int kind, ObjID obj, ObjID donor)
{
    IObjectQuery *heirs;
    sHierarchyMsg msg;
    uint i;

    m_pCache->Flush(obj, FLUSH_ALL_TRAITS);
    heirs = Query(obj, kTraitQueryAllDescendents);
    m_pCache->FlushObjSet(heirs, FLUSH_ALL_TRAITS);
    SafeRelease(heirs);
    msg.kind = kind;
    msg.obj = obj;
    msg.donor = donor;
    for (i = 0; i < m_Listeners.Size(); ++i)
        m_Listeners[i].func(&msg, m_Listeners[i].data);
}

// Dromed.exe 0x004FB300: removes obj's archetype links except one to
// archetype (TRUE if that one is there).
int cTraitManager::RemoveArchetypeLinks(ObjID obj, ObjID archetype)
{
    ILinkQuery *query = m_pMetaProps->Query(obj, LINKOBJ_WILDCARD);
    int found = FALSE;
    LinkID id;
    sLink link;

    for (; !query->Done(); query->Next()) {
        id = query->ID();
        if (*(tMetaPropertyPriority *)query->Data() != 0)
            continue;
        if (!found && obj != archetype) {
            m_pMetaProps->Get(id, &link);
            if (link.source == obj && link.dest == archetype) {
                found = TRUE;
                continue;
            }
        }
        m_pMetaProps->Remove(id);
    }
    SafeRelease(query);
    return found;
}

// Dromed.exe 0x004FB3B0
void cTraitManager::AddArchetypeLink(ObjID obj, ObjID archetype)
{
    tMetaPropertyPriority priority = 0;

    m_pMetaProps->AddFull(obj, archetype, &priority);
}

// Dromed.exe 0x004FB3E0
void cTraitManager::MetaPropListener(sRelationListenMsg *msg, void *data)
{
    ((cTraitManager *)data)
        ->SendListenMessage((msg->type & kListenLinkPostMortem) ? kDonorRemoved : kDonorAdded, msg->link.source,
                            msg->link.dest);
}

// Dromed.exe 0x004FB410
HRESULT TraitManagerCreate()
{
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);

    return new cTraitManager(outer) != NULL ? S_OK : E_FAIL;
}
