// Thief PPC: src\object\objsys.cpp: the object system. It hands out the
// object IDs (one bit per ID in BaseActiveArray, a list of the active and
// of the free concrete IDs), tells the property, link and trait managers
// and the listeners about every object and database change, and saves and
// loads the ID space ("ObjVec").
//
// Thief has no networked objects: ObjNetworkCategory (netprops.cpp) is 0
// for every object, so the proxy and host slots take their single-player
// paths; the proxy manager of the shared tree is not reconstructed.

#include "appagg.h"
#include "aggmemb.h"
#include "config.h"
#include "dynarray.h"
#include "iobjsys.h"
#include "linkman.h"
#include "netprops.h"
#include "objremap.h"
#include "osysbase.h"
#include "playrobj.h"
#include "propface.h"
#include "propman.h"
#include "tagfile.h"
#include "traitman.h"

DEFINE_LG_GUID(IID_IObjectSystem, 0x300);

static const char kFile[] = "r:\\prj\\campatch\\skup\\campatch\\src\\objsys.cpp";

ObjID gMinObjID = -128;
ObjID gMaxObjID = 128;
uchar *BaseActiveArray;
static ObjID BottomObj = ROOT_ARCHETYPE; // Dromed.exe 0x006A9D78, lowest abstract ID in use
static ObjID TopObj = OBJ_NULL;          // Dromed.exe 0x006A9D7C, highest concrete ID in use

#define ARRAY_SIZE() ((gMaxObjID - gMinObjID + 7) / 8)

// The x:\prj\tech\h\dlist.h list of IDs: nodes of { next, prev, value }.
class cObjList {
public:
    struct cNode {
        cNode *pNext;
        cNode *pPrev;
        ObjID value;
    };

    cObjList() : m_pFirst(NULL), m_pLast(NULL) {}
    ~cObjList() { DestroyAll(); }

    cNode *GetFirst() const { return m_pFirst; }

    void Append(ObjID value)
    {
        cNode *node = new cNode;

        node->value = value;
        node->pNext = NULL;
        node->pPrev = m_pLast;
        if (m_pLast != NULL)
            m_pLast->pNext = node;
        else
            m_pFirst = node;
        m_pLast = node;
    }

    void Prepend(ObjID value)
    {
        cNode *node = new cNode;

        node->value = value;
        node->pPrev = NULL;
        node->pNext = m_pFirst;
        if (m_pFirst != NULL)
            m_pFirst->pPrev = node;
        else
            m_pLast = node;
        m_pFirst = node;
    }

    void Delete(cNode *node)
    {
        if (node->pNext != NULL)
            node->pNext->pPrev = node->pPrev;
        else
            m_pLast = node->pPrev;
        if (node->pPrev != NULL)
            node->pPrev->pNext = node->pNext;
        else
            m_pFirst = node->pNext;
        delete node;
    }

    void DestroyAll()
    {
        while (m_pFirst != NULL)
            Delete(m_pFirst);
    }

private:
    cNode *m_pFirst;
    cNode *m_pLast;
};

class cObjectSystem : public IObjectSystem {
public:
    cObjectSystem(IUnknown *outer);
    virtual ~cObjectSystem();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual ObjID Create(ObjID archetype, eObjConcreteness concrete);
    virtual ObjID BeginCreate(ObjID archetype, eObjConcreteness concrete);
    virtual HRESULT EndCreate(ObjID obj);
    virtual HRESULT Destroy(ObjID obj);
    virtual HRESULT CloneObject(ObjID to, ObjID from);
    virtual HRESULT Reset();
    virtual int Exists(ObjID obj);
    virtual HRESULT NameObject(ObjID obj, const char *name);
    virtual const char *GetName(ObjID obj);
    virtual ObjID GetObjectNamed(const char *name);
    virtual HRESULT SetObjTransience(ObjID obj, int transient);
    virtual int ObjIsTransient(ObjID obj);
    virtual HRESULT SetObjImmobility(ObjID obj, int immobile);
    virtual int ObjIsImmobile(ObjID obj);
    virtual IObjectQuery *Iter(eObjConcreteness which);
    virtual IProperty *GetCoreProperty(eObjSysProperty which);
    virtual HRESULT DatabaseNotify(eObjNotifyMsg msg, ObjNotifyData data);
    virtual HRESULT PurgeObjects() { return S_OK; }
    virtual tObjListenerHandle Listen(sObjListenerDesc *desc);
    virtual HRESULT Unlisten(tObjListenerHandle handle);
    virtual ObjID MaxObjID();
    virtual ObjID MinObjID();
    virtual HRESULT Lock();
    virtual HRESULT Unlock();
    virtual int IsObjSavePartition(ObjID obj, eObjPartition partition);
    virtual int IsObjLoadPartition(ObjID obj, eObjPartition partition);
    virtual eObjPartition ObjDefaultPartition(ObjID obj);
    virtual ObjID RemapOnLoad(ObjID obj);
    virtual HRESULT SetSubPartitionFilter(eObjPartition subpartition, const sObjPartitionFilter *filter);
    virtual void ObjRegisterProxy(ObjID host, short hostObj, ObjID proxy);
    virtual int ObjIsProxy(ObjID obj);
    virtual int ObjHostedHere(ObjID obj);
    virtual ObjID ObjGetProxy(ObjID host, short hostObj);
    virtual ObjID ObjHostPlayer(ObjID obj);
    virtual short ObjHostObjID(ObjID obj);
    virtual void ObjHostInfo(ObjID obj, ObjID *host, short *hostObj);

    static cObjectSystem *TheObjSys; // Dromed.exe 0x007BA4B4

private:
    HRESULT Init();
    HRESULT End();
    void build_obj_lists();
    ObjID get_next_obj(eObjConcreteness concrete);
    void remove_obj(ObjID obj);
    void notify_obj(ObjID obj, eObjNotifyMsg msg);
    void notify_obj_all(eObjConcreteness which, eObjNotifyMsg msg);
    void send_post_load(eObjPartition partition);
    void SaveActiveArray(ITagFile *file, eObjPartition partition);
    HRESULT LoadActiveArray(ITagFile *file, eObjPartition partition);
    IInvStringProperty *SymName();

    // The aggregate member control (cComplexAggregateControl at +0x08).
    static HRESULT ControlInit(void *objSys) { return ((cObjectSystem *)objSys)->Init(); }
    static HRESULT ControlEnd(void *objSys) { return ((cObjectSystem *)objSys)->End(); }
    static HRESULT ControlRelease(void *objSys)
    {
        delete (cObjectSystem *)objSys;
        return S_OK;
    }

    IUnknown *m_pOuter;                       // +0x04
    IPropertyManager *m_pPropMan;             // +0x14
    ILinkManager *m_pLinkMan;                 // +0x18
    ITraitManager *m_pTraitMan;               // +0x1C
    IInvStringProperty *m_pSymName;           // +0x20, made on first use
    IBoolProperty *m_pTransient;              // +0x24
    IBoolProperty *m_pImmobile;               // +0x28
    cObjList m_ActiveObjs;                    // +0x35, concrete IDs in use
    cObjList m_FreeObjs;                      // +0x3D, concrete IDs below TopObj not in use
    cObjList m_LoadedObjs;                    // +0x45, concrete IDs loaded, until post-load
    cObjList m_DeletedObjs;                   // +0x4D, destroyed while locked
    int m_nLockCount;                         // +0x55
    cDynArray<sObjListenerDesc> m_Listeners;  // +0x59
    sObjPartitionFilter m_SubPartFilters[8];  // +0x61, one per partition bit from 0x100
};

cObjectSystem *cObjectSystem::TheObjSys;

// Dromed.exe 0x006A9D80: after the property manager (1.37 also orders it
// after the interface at 0x0066EFF8, which netman.obj and simtime.obj
// use, most likely INetManager; the port has none).
static const sRelativeConstraint Constraints[] = {
    { kConstrainAfter, &IID_IPropertyManager },
    { kNullConstraint, NULL }
};

// Dromed.exe 0x0042BD90
cObjectSystem::cObjectSystem(IUnknown *outer)
    : m_pOuter(outer), m_pPropMan(NULL), m_pLinkMan(NULL), m_pTraitMan(NULL), m_pSymName(NULL),
      m_pTransient(NULL), m_pImmobile(NULL), m_nLockCount(0)
{
    sAggAddInfo info;
    int i;

    for (i = 0; i < 8; ++i) {
        m_SubPartFilters[i].func = NULL;
        m_SubPartFilters[i].data = NULL;
    }
    if (outer != NULL) {
        info.pID = &IID_IObjectSystem;
        info.pszName = "IID_IObjectSystem";
        info.pAggregated = this;
        info.pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, ControlInit, ControlEnd, NULL);
        info.controlPriority = 0x4000;
        info.pControlConstraints = Constraints;
        AddToAggregate(outer, &info, 1);
        info.pControl->Release();
    }
    TheObjSys = this;
}

// Dromed.exe 0x0042BE80
cObjectSystem::~cObjectSystem()
{
    TheObjSys = NULL;
}

// Dromed.exe 0x006A9D98 and 0x006A9DC8
static const sPropertyDesc transdesc = { "Transient", kPropertyNoInherit, NULL, 0, 0, "Object System", "Transient" };
static const sPropertyDesc immobiledesc = { "Immobile", 0, NULL, 0, 0, "Object System", "Immobile" };

// Dromed.exe 0x0042C0A0
static IBoolProperty *CreateTransience()
{
    return CreateBoolProperty(&transdesc, kPropertyImplSparseHash);
}

// Dromed.exe 0x0042C0B0
static IBoolProperty *CreateImmobility()
{
    return CreateBoolProperty(&immobiledesc, kPropertyImplSparseHash);
}

// Dromed.exe 0x0042C0C0: every concrete object is a mission object.
static int mission_subpart_filter_func(ObjID, const sObjPartitionFilter *)
{
    return TRUE;
}

// Dromed.exe 0x0042BFC0: the ID space from obj_min/obj_max (dark.cfg:
// -6144 and 2048), rounded out to multiples of 8.
HRESULT cObjectSystem::Init()
{
    sObjPartitionFilter filter;

    config_get_int("obj_min", &gMinObjID);
    config_get_int("obj_max", &gMaxObjID);
    gMaxObjID = (gMaxObjID + 7) - (gMaxObjID + 7) % 8;
    gMinObjID &= ~7;
    BaseActiveArray = new uchar[ARRAY_SIZE()];
    m_pPropMan = AppGetObj(IPropertyManager);
    m_pLinkMan = AppGetObj(ILinkManager);
    m_pTraitMan = AppGetObj(ITraitManager);
    m_pTransient = CreateTransience();
    m_pImmobile = CreateImmobility();
    build_obj_lists();
    filter.func = mission_subpart_filter_func;
    filter.data = NULL;
    SetSubPartitionFilter(kObjPartMission, &filter);
    return S_OK;
}

// Dromed.exe 0x0042C0D0
HRESULT cObjectSystem::End()
{
    delete[] BaseActiveArray;
    BaseActiveArray = NULL;
    SafeRelease(m_pPropMan);
    SafeRelease(m_pLinkMan);
    SafeRelease(m_pTraitMan);
    SafeRelease(m_pTransient);
    SafeRelease(m_pImmobile);
    SafeRelease(m_pSymName);
    return S_OK;
}

// Dromed.exe 0x0042C150
HRESULT cObjectSystem::Reset()
{
    DatabaseNotify(kObjNotifyReset, NULL);
    return S_OK;
}

// Dromed.exe 0x0042C170: TopObj is the highest concrete ID in use; every
// ID below it is on the active or the free list.
void cObjectSystem::build_obj_lists()
{
    ObjID obj;

    m_ActiveObjs.DestroyAll();
    m_FreeObjs.DestroyAll();
    TopObj = OBJ_NULL;
    for (obj = gMaxObjID - 1; obj >= 0; --obj) {
        if (ObjExists(obj) && obj > TopObj) {
            TopObj = obj;
            break;
        }
    }
    for (obj = 1; obj <= TopObj; ++obj) {
        if (ObjExists(obj))
            m_ActiveObjs.Append(obj);
        else
            m_FreeObjs.Append(obj);
    }
}

// Dromed.exe 0x0042C3B0: abstract IDs count down from -1 (the first free
// one), concrete IDs come from the free list or above TopObj.
ObjID cObjectSystem::get_next_obj(eObjConcreteness concrete)
{
    ObjID obj;

    if (concrete == kObjectAbstract) {
        for (obj = ROOT_ARCHETYPE; obj >= gMinObjID; --obj) {
            if (!ObjExists(obj))
                break;
        }
        if (obj < gMinObjID) {
            CriticalMsg("Ran out of abstract obj ID's\nRe-run with a larger obj_min.", kFile, 0x10E);
            return OBJ_NULL;
        }
        if (obj < BottomObj)
            BottomObj = obj;
    } else {
        cObjList::cNode *node = m_FreeObjs.GetFirst();

        if (node != NULL) {
            obj = node->value;
            m_FreeObjs.Delete(node);
        } else {
            obj = ++TopObj;
        }
        if (obj >= gMaxObjID) {
            CriticalMsg("Ran out of concrete obj ID's\nRe-run with a larger obj_max.", kFile, 0x124);
            if (TopObj >= gMaxObjID)
                TopObj = gMaxObjID - 1;
            return OBJ_NULL;
        }
        m_ActiveObjs.Append(obj);
    }
    BaseActiveElem(obj) |= BaseActiveMask(obj);
    return obj;
}

// Dromed.exe 0x0042C570: an existing concrete object that is no donor is
// cloned: the new object gets its archetype, then its donors and
// properties. 1.37 goes on with OBJ_NULL when the IDs ran out.
ObjID cObjectSystem::BeginCreate(ObjID archetype, eObjConcreteness concrete)
{
    ObjID exemplar = archetype, obj;
    int clone = TRUE;

    Lock();
    if (concrete != kObjectConcrete && archetype > 0)
        CriticalMsg("concrete == kObjectConcrete || OBJ_IS_ABSTRACT(archetype) || archetype == OBJ_NULL", kFile, 0x139);
    if (!ObjExists(archetype))
        archetype = OBJ_NULL;
    if (archetype == OBJ_NULL || archetype < 0 || m_pTraitMan->ObjIsDonor(archetype))
        clone = FALSE;
    obj = get_next_obj(concrete);
    if (clone)
        archetype = m_pTraitMan->GetArchetype(exemplar);
    m_pTraitMan->AddObject(obj, archetype);
    notify_obj(obj, kObjNotifyBeginCreate);
    if (clone)
        CloneObject(obj, exemplar);
    return obj;
}

// Dromed.exe 0x0042C650: S_FALSE for OBJ_NULL.
HRESULT cObjectSystem::EndCreate(ObjID obj)
{
    HRESULT result = S_FALSE;

    if (obj != OBJ_NULL) {
        notify_obj(obj, kObjNotifyCreate);
        result = S_OK;
    }
    Unlock();
    return result;
}

// Dromed.exe 0x0042C680
ObjID cObjectSystem::Create(ObjID archetype, eObjConcreteness concrete)
{
    ObjID obj = BeginCreate(archetype, concrete);

    EndCreate(obj);
    return obj;
}

// Dromed.exe 0x0042C6B0: while locked, the object is queued (once) and
// S_FALSE returned; otherwise it goes now.
HRESULT cObjectSystem::Destroy(ObjID obj)
{
    cObjList::cNode *node;

    if (obj == OBJ_NULL)
        return S_FALSE;
    if (!ObjExists(obj))
        return E_FAIL;
    if (m_nLockCount > 0) {
        for (node = m_DeletedObjs.GetFirst(); node != NULL; node = node->pNext) {
            if (node->value == obj)
                return S_FALSE;
        }
        m_DeletedObjs.Prepend(obj);
        return S_FALSE;
    }
    Lock();
    remove_obj(obj);
    Unlock();
    return S_OK;
}

// Dromed.exe 0x0042C7D0
void cObjectSystem::remove_obj(ObjID obj)
{
    cObjList::cNode *node;

    BaseActiveElem(obj) &= ~BaseActiveMask(obj);
    notify_obj(obj, kObjNotifyDelete);
    if (OBJ_IS_CONCRETE(obj)) {
        for (node = m_ActiveObjs.GetFirst(); node != NULL; node = node->pNext) {
            if (node->value == obj) {
                m_ActiveObjs.Delete(node);
                break;
            }
        }
        if (obj == TopObj)
            --TopObj;
        else
            m_FreeObjs.Append(obj);
    }
}

// Dromed.exe 0x0042C910
HRESULT cObjectSystem::Lock()
{
    ++m_nLockCount;
    return S_OK;
}

// Dromed.exe 0x0042C920: the last Unlock destroys the queued objects (the
// count held up meanwhile) and returns S_OK; the others S_FALSE.
HRESULT cObjectSystem::Unlock()
{
    HRESULT result = S_FALSE;
    cObjList::cNode *node, *next;

    if (++m_nLockCount == 2) {
        for (node = m_DeletedObjs.GetFirst(); node != NULL; node = next) {
            next = node->pNext;
            remove_obj(node->value);
            m_DeletedObjs.Delete(node);
        }
        result = S_OK;
    }
    m_nLockCount -= 2;
    if (m_nLockCount < 0)
        CriticalMsg("mLockCount >= 0", kFile, 0x227);
    return result;
}

// Dromed.exe 0x0042C9D0: the donors other than the archetype (priority
// 0), then every property from that may be cloned and from has itself.
HRESULT cObjectSystem::CloneObject(ObjID to, ObjID from)
{
    IObjectQuery *objQuery = m_pTraitMan->Query(from, kTraitQueryDonors);
    IDonorQuery *query = NULL;
    sPropertyIter iter;
    IProperty *prop;
    tDonorPriority priority;

    if (objQuery != NULL && objQuery->QueryInterface(&IID_IDonorQuery, (void **)&query) != S_OK)
        query = NULL;
    for (; !query->Done(); query->Next()) {
        priority = query->Priority();
        if (priority != 0)
            m_pTraitMan->AddObjMetaPropertyPrioritized(to, query->Object(), priority);
    }
    SafeRelease(query);
    SafeRelease(objQuery);

    m_pPropMan->BeginIter(&iter);
    for (prop = m_pPropMan->NextIter(&iter); prop != NULL; prop = m_pPropMan->NextIter(&iter)) {
        if ((prop->Describe()->flags & kPropertyNoClone) == 0 && prop->IsSimplyRelevant(from))
            prop->Copy(to, from);
        prop->Release();
    }
    return S_OK;
}

static const TagFileTag VecTag = { "ObjVec" };
static const TagVersion VecVersion = { 0, 2 };          // Dromed.exe 0x00672AD0
static const TagVersion MinMaxAddedVersion = { 0, 2 };  // Dromed.exe 0x00672AD8

// The block's two IDs are little-endian on disk.
static void MoveLE32(ITagFile *file, ObjID *value, int writing)
{
    uchar bytes[4];
    ulong v;

    if (writing) {
        v = (ulong)*value;
        bytes[0] = (uchar)v;
        bytes[1] = (uchar)(v >> 8);
        bytes[2] = (uchar)(v >> 16);
        bytes[3] = (uchar)(v >> 24);
    }
    file->Move((char *)bytes, 4);
    if (!writing)
        *value = (ObjID)(bytes[0] | (bytes[1] << 8) | (bytes[2] << 16) | ((ulong)bytes[3] << 24));
}

// Dromed.exe 0x0042CAE0: { s32 min, s32 max, the bits }, with the bits
// outside the partition cleared (sub-partitions by IsObjSavePartition).
void cObjectSystem::SaveActiveArray(ITagFile *file, eObjPartition partition)
{
    TagVersion version = VecVersion;
    ObjID minObj = 0, maxObj = 0, obj;
    uchar *temp;
    int start, end;

    if (file->OpenBlock(&VecTag, &version) < 0)
        return;
    partition = NOTIFY_PARTITION(partition);
    temp = new uchar[ARRAY_SIZE()];
    memset(temp, 0, ARRAY_SIZE());
    if (partition & kObjPartAbstract)
        minObj = gMinObjID;
    if (partition & kObjPartConcrete)
        maxObj = gMaxObjID;
    start = ObjActiveIdx(minObj - gMinObjID);
    end = ObjActiveIdx(maxObj - gMinObjID);
    memcpy(temp + start, BaseActiveArray + start, end - start);
    if (partition & ~kObjParts) {
        for (obj = minObj; obj < maxObj; ++obj) {
            if (!IsObjSavePartition(obj, partition))
                temp[ObjActiveIdx(obj - gMinObjID)] &= ~ObjActiveMask(obj - gMinObjID);
        }
    }
    MoveLE32(file, &gMinObjID, TRUE);
    MoveLE32(file, &gMaxObjID, TRUE);
    file->Move((char *)temp, ARRAY_SIZE());
    delete[] temp;
    file->CloseBlock();
}

// Dromed.exe 0x0042CCA0: abstract bits are ORed in; a concrete ID already
// in use is moved to the first ID free in both (and remapped). A file
// whose space does not fit returns E_FAIL with the block left open, as in
// 1.37.
HRESULT cObjectSystem::LoadActiveArray(ITagFile *file, eObjPartition partition)
{
    TagVersion version = VecVersion;
    ObjID minObj = -128, maxObj = 128, obj, free;
    uchar *temp;
    int size, offset, i;

    if (file->OpenBlock(&VecTag, &version) < 0)
        return S_OK;
    partition = NOTIFY_PARTITION(partition);
    if (version.major >= MinMaxAddedVersion.major && version.minor >= MinMaxAddedVersion.minor) {
        MoveLE32(file, &minObj, FALSE);
        MoveLE32(file, &maxObj, FALSE);
    }
    if (minObj < gMinObjID || maxObj > gMaxObjID)
        return E_FAIL;
    size = (maxObj - minObj + 7) / 8;
    temp = new uchar[size];
    file->Move((char *)temp, size);
    offset = (minObj - gMinObjID) / 8;
    if (partition & kObjPartAbstract) {
        for (i = 0; i < -minObj / 8; ++i)
            BaseActiveArray[i + offset] |= temp[i];
    }
    if (partition & kObjPartConcrete) {
        for (obj = 1; obj < gMaxObjID; ++obj) {
            if ((temp[ObjActiveIdx(obj - minObj)] & ObjActiveMask(obj - minObj)) == 0)
                continue;
            if (ObjExists(obj)) {
                for (free = 1; free < gMaxObjID; ++free) {
                    if ((temp[ObjActiveIdx(free - minObj)] & ObjActiveMask(free - minObj)) == 0 && !ObjExists(free))
                        break;
                }
                if (free < gMaxObjID)
                    BaseActiveElem(free) |= BaseActiveMask(free);
                AddObjMappingToTable(free, obj);
                m_LoadedObjs.Append(free);
            } else {
                BaseActiveElem(obj) |= BaseActiveMask(obj);
                m_LoadedObjs.Append(obj);
            }
        }
    }
    delete[] temp;
    file->CloseBlock();
    return S_OK;
}

// Dromed.exe 0x0042D3C0: transient objects are left out of a save.
static void hide_transients(IBoolProperty *transient)
{
    sPropertyObjIter iter;
    ObjID obj;
    int value;

    transient->IterStart(&iter);
    while (transient->IterNextValue(&iter, &obj, &value)) {
        if (value)
            BaseActiveElem(obj) &= ~BaseActiveMask(obj);
    }
    transient->IterStop(&iter);
}

// Dromed.exe 0x0042D460
static void unhide_transients(IBoolProperty *transient)
{
    sPropertyObjIter iter;
    ObjID obj;
    int value;

    transient->IterStart(&iter);
    while (transient->IterNextValue(&iter, &obj, &value)) {
        if (value)
            BaseActiveElem(obj) |= BaseActiveMask(obj);
    }
    transient->IterStop(&iter);
}

// Dromed.exe 0x0042D050: the object system's part of a database message,
// then the managers (the trait manager first for kObjNotifyDefault, so
// the root archetype exists for the others, else last).
HRESULT cObjectSystem::DatabaseNotify(eObjNotifyMsg msg, ObjNotifyData data)
{
    ITagFile *file = (ITagFile *)data;
    ObjID obj;

    switch (NOTIFY_MSG(msg)) {
    case kObjNotifyReset:
        m_ActiveObjs.DestroyAll();
        m_FreeObjs.DestroyAll();
        ClearObjMappingTable();
        memset(BaseActiveArray, 0, ARRAY_SIZE());
        break;
    case kObjNotifySave:
        if (msg & kObjPartConcrete)
            SaveObjMappingTable(file);
        if (!config_is_defined("save_transients"))
            hide_transients(m_pTransient);
        SaveActiveArray(file, msg);
        break;
    case kObjNotifyLoad:
        if (msg & kObjPartConcrete)
            LoadObjMappingTable(file);
        LoadActiveArray(file, msg);
        if (msg & kObjPartAbstract) {
            BaseActiveElem(ROOT_ARCHETYPE) |= BaseActiveMask(ROOT_ARCHETYPE);
            for (obj = ROOT_ARCHETYPE; obj >= gMinObjID; --obj) {
                if (ObjExists(obj))
                    BottomObj = obj;
            }
        }
        build_obj_lists();
        break;
    case kObjNotifyDefault:
        TopObj = OBJ_NULL;
        BottomObj = ROOT_ARCHETYPE;
        BaseActiveElem(ROOT_ARCHETYPE) |= BaseActiveMask(ROOT_ARCHETYPE);
        BaseActiveElem(OBJ_NULL) &= ~BaseActiveMask(OBJ_NULL);
        build_obj_lists();
        break;
    case kObjNotifyPostLoad:
        BaseActiveElem(OBJ_NULL) &= ~BaseActiveMask(OBJ_NULL);
        break;
    }

    if (NOTIFY_MSG(msg) == kObjNotifyDefault)
        m_pTraitMan->Notify(msg, data);
    m_pLinkMan->Notify(msg, data);
    m_pPropMan->Notify(msg, data);
    if (NOTIFY_MSG(msg) != kObjNotifyDefault)
        m_pTraitMan->Notify(msg, data);

    if (NOTIFY_MSG(msg) == kObjNotifySave) {
        if (!config_is_defined("save_transients"))
            unhide_transients(m_pTransient);
    } else if (NOTIFY_MSG(msg) == kObjNotifyPostLoad) {
        send_post_load(NOTIFY_PARTITION(msg));
    }
    return S_OK;
}

// The abstract IDs from -1 down to the lowest in use.
class cAbstractObjQuery : public cBaseObjectQuery {
public:
    cAbstractObjQuery() : m_LastObj(BottomObj), m_NextObj(ROOT_ARCHETYPE) {}

    virtual int Done();
    virtual ObjID Object() { return m_NextObj; }
    virtual HRESULT Next();

private:
    ObjID m_LastObj; // +0x08
    ObjID m_NextObj; // +0x0C
};

// Dromed.exe 0x0042D6C0
int cAbstractObjQuery::Done()
{
    return m_NextObj < m_LastObj;
}

// Dromed.exe 0x0042D6E0
HRESULT cAbstractObjQuery::Next()
{
    for (--m_NextObj; !Done(); --m_NextObj) {
        if (ObjExists(m_NextObj))
            break;
    }
    return S_OK;
}

// The active list, in order.
class cConcreteObjQuery : public cBaseObjectQuery {
public:
    cConcreteObjQuery(cObjList::cNode *first) : m_pNode(first), m_pNext(first != NULL ? first->pNext : NULL) {}

    virtual int Done() { return m_pNode == NULL; }
    virtual ObjID Object();
    virtual HRESULT Next();

private:
    cObjList::cNode *m_pNode; // +0x08
    cObjList::cNode *m_pNext; // +0x0C, taken before the current node can go
};

// Dromed.exe 0x0042D750
ObjID cConcreteObjQuery::Object()
{
    return m_pNode->value;
}

// Dromed.exe 0x0042D760
HRESULT cConcreteObjQuery::Next()
{
    if (m_pNode != NULL)
        m_pNode = m_pNext;
    if (m_pNext != NULL)
        m_pNext = m_pNext->pNext;
    return S_OK;
}

// The concrete objects, then the abstract ones.
class cAllObjQuery : public cBaseObjectQuery {
public:
    cAllObjQuery(cObjList::cNode *first) : m_pQuery(new cConcreteObjQuery(first)), m_bDoAbstract(TRUE) { Skip(); }
    virtual ~cAllObjQuery() { SafeRelease(m_pQuery); }

    virtual int Done();
    virtual ObjID Object() { return m_pQuery->Object(); }
    virtual HRESULT Next();

private:
    void Skip()
    {
        if (m_pQuery->Done() && m_bDoAbstract) {
            SafeRelease(m_pQuery);
            m_bDoAbstract = FALSE;
            m_pQuery = new cAbstractObjQuery;
        }
    }

    IObjectQuery *m_pQuery; // +0x08
    int m_bDoAbstract;      // +0x0C
};

// Dromed.exe 0x0042D790
int cAllObjQuery::Done()
{
    return !m_bDoAbstract && m_pQuery->Done();
}

// Dromed.exe 0x0042D7C0
HRESULT cAllObjQuery::Next()
{
    m_pQuery->Next();
    Skip();
    return S_OK;
}

// Dromed.exe 0x0042D500
IObjectQuery *cObjectSystem::Iter(eObjConcreteness which)
{
    switch (which) {
    case kObjectConcrete:
        return new cConcreteObjQuery(m_ActiveObjs.GetFirst());
    case kObjectAbstract:
        return new cAbstractObjQuery;
    case kObjectAll:
        return new cAllObjQuery(m_ActiveObjs.GetFirst());
    }
    return CreateEmptyObjectQuery();
}

// Dromed.exe 0x0042D8A0
int cObjectSystem::Exists(ObjID obj)
{
    if (obj < gMinObjID || obj >= gMaxObjID)
        return FALSE;
    return BaseActiveElem(obj) & BaseActiveMask(obj);
}

// Dromed.exe 0x0042D900
ObjID cObjectSystem::MaxObjID()
{
    return gMaxObjID;
}

// Dromed.exe 0x0042D910
ObjID cObjectSystem::MinObjID()
{
    return gMinObjID;
}

// Dromed.exe 0x0042D920: the managers hear of a deletion after the
// listeners, of everything else before them.
void cObjectSystem::notify_obj(ObjID obj, eObjNotifyMsg msg)
{
    uint i;

    if (msg != kObjNotifyDelete) {
        m_pPropMan->Notify(msg, (PropNotifyData)(long)obj);
        m_pLinkMan->Notify(msg, (RelationNotifyData)(long)obj);
        m_pTraitMan->Notify(msg, (ObjNotifyData)(long)obj);
    }
    for (i = 0; i < m_Listeners.Size(); ++i) {
        if (m_Listeners[i].func != NULL)
            m_Listeners[i].func(obj, msg, m_Listeners[i].data);
    }
    if (msg == kObjNotifyDelete) {
        m_pPropMan->Notify(kObjNotifyDelete, (PropNotifyData)(long)obj);
        m_pLinkMan->Notify(kObjNotifyDelete, (RelationNotifyData)(long)obj);
        m_pTraitMan->Notify(kObjNotifyDelete, (ObjNotifyData)(long)obj);
    }
}

// Dromed.exe 0x0042D9E0
void cObjectSystem::notify_obj_all(eObjConcreteness which, eObjNotifyMsg msg)
{
    IObjectQuery *query = Iter(which);

    for (; !query->Done(); query->Next())
        notify_obj(query->Object(), msg);
    SafeRelease(query);
}

// Dromed.exe 0x0042DA30: kObjNotifyLoadObj for every abstract object and
// every concrete one just loaded.
void cObjectSystem::send_post_load(eObjPartition partition)
{
    cObjList::cNode *node;

    if (partition & kObjPartAbstract)
        notify_obj_all(kObjectAbstract, kObjNotifyLoadObj);
    if (partition & kObjPartConcrete) {
        while ((node = m_LoadedObjs.GetFirst()) != NULL) {
            notify_obj(node->value, kObjNotifyLoadObj);
            m_LoadedObjs.Delete(node);
        }
    }
}

// Dromed.exe 0x0042DAD0: the reference AppGetAggregated took on the outer
// object is kept, as in 1.37.
HRESULT ObjectSystemCreate()
{
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);

    return new cObjectSystem(outer) != NULL ? S_OK : E_FAIL;
}

// Dromed.exe 0x0042DB20
HRESULT cObjectSystem::SetObjTransience(ObjID obj, int transient)
{
    if (transient)
        m_pTransient->Set(obj, transient);
    else
        m_pTransient->Delete(obj);
    return S_OK;
}

// Dromed.exe 0x0042DB60
int cObjectSystem::ObjIsTransient(ObjID obj)
{
    int value = FALSE;

    m_pTransient->Get(obj, &value);
    return value;
}

// Dromed.exe 0x0042DB90
HRESULT cObjectSystem::SetObjImmobility(ObjID obj, int immobile)
{
    if (immobile)
        m_pImmobile->Set(obj, immobile);
    else
        m_pImmobile->Delete(obj);
    return S_OK;
}

// Dromed.exe 0x0042DBD0
int cObjectSystem::ObjIsImmobile(ObjID obj)
{
    int value = FALSE;

    m_pImmobile->Get(obj, &value);
    return value;
}

// Dromed.exe 0x0042DC00: the proxy manager (objproxy.cpp) of the shared
// tree's network code; single-player Thief registers no proxies.
void cObjectSystem::ObjRegisterProxy(ObjID, short, ObjID)
{
}

// Dromed.exe 0x0042DC70
int cObjectSystem::ObjIsProxy(ObjID obj)
{
    return obj != OBJ_NULL && ObjNetworkCategory(obj) != kObjNetworkNone && ObjHostPlayer(obj) != gPlayerObj;
}

// Dromed.exe 0x0042DC20
int cObjectSystem::ObjHostedHere(ObjID obj)
{
    ObjID host;

    if (obj == OBJ_NULL || ObjNetworkCategory(obj) == kObjNetworkNone)
        return FALSE;
    host = ObjHostPlayer(obj);
    return host == gPlayerObj && gPlayerObj != OBJ_NULL;
}

// Dromed.exe 0x0042DCB0: no proxies (see ObjRegisterProxy).
ObjID cObjectSystem::ObjGetProxy(ObjID, short)
{
    return OBJ_NULL;
}

// Dromed.exe 0x0042DCD0: a local object has no host. The networked
// categories (the network's player, or the host property's) are not
// reconstructed: Thief has no networked objects.
ObjID cObjectSystem::ObjHostPlayer(ObjID obj)
{
    if (ObjNetworkCategory(obj) != kObjNetworkNone)
        CriticalMsg("Unknown network category", kFile, 0x4CC);
    return OBJ_NULL;
}

// Dromed.exe 0x0042DD50
short cObjectSystem::ObjHostObjID(ObjID obj)
{
    return (short)obj;
}

// Dromed.exe 0x0042DD90
void cObjectSystem::ObjHostInfo(ObjID obj, ObjID *host, short *hostObj)
{
    *host = OBJ_NULL;
    *hostObj = (short)obj;
}

// Dromed.exe 0x0042DE90: the "SymName" property, made on first use.
IInvStringProperty *cObjectSystem::SymName()
{
    IProperty *prop;
    IInvStringProperty *symName = NULL;

    if (m_pSymName == NULL) {
        prop = m_pPropMan->GetPropertyNamed("SymName");
        prop->QueryInterface(&IID_IInvStringProperty, (void **)&symName);
        SafeRelease(prop);
        m_pSymName = symName;
    }
    return m_pSymName;
}

// Dromed.exe 0x0042DE30: an empty name removes the object's name.
HRESULT cObjectSystem::NameObject(ObjID obj, const char *name)
{
    IInvStringProperty *symName = SymName();

    if (name != NULL && *name != '\0')
        symName->Set(obj, name);
    else
        symName->Delete(obj);
    return S_OK;
}

// Dromed.exe 0x0042DED0
const char *cObjectSystem::GetName(ObjID obj)
{
    const char *name = NULL;

    SymName()->Get(obj, &name);
    return name;
}

// Dromed.exe 0x0042DF10
ObjID cObjectSystem::GetObjectNamed(const char *name)
{
    ObjID obj = OBJ_NULL;

    SymName()->GetObj(name, &obj);
    return obj;
}

// Dromed.exe 0x0042DF50: AddRef'd. The first request for the name
// property makes it but answers GetProperty(-1), as in 1.37.
IProperty *cObjectSystem::GetCoreProperty(eObjSysProperty which)
{
    IProperty *prop = NULL;

    switch (which) {
    case kSymNameProperty:
        prop = m_pSymName;
        if (prop == NULL)
            SymName();
        break;
    case kTransienceProperty:
        prop = m_pTransient;
        break;
    case kImmobilityProperty:
        prop = m_pImmobile;
        break;
    }
    if (prop == NULL)
        return m_pPropMan->GetProperty(-1);
    prop->AddRef();
    return prop;
}

// Dromed.exe 0x0042DFB0: the handle is the listener's index.
tObjListenerHandle cObjectSystem::Listen(sObjListenerDesc *desc)
{
    if (desc->func == NULL)
        CriticalMsg("desc->func", kFile, 0x54B);
    m_Listeners.Append(*desc);
    return (tObjListenerHandle)m_Listeners.Size() - 1;
}

// Dromed.exe 0x0042E020: clears the entry, then drops trailing empty ones.
HRESULT cObjectSystem::Unlisten(tObjListenerHandle handle)
{
    uint size;

    m_Listeners[handle].func = NULL;
    size = m_Listeners.Size();
    while (size > 0 && m_Listeners[size - 1].func == NULL)
        --size;
    if (size != m_Listeners.Size())
        m_Listeners.SetSize(size);
    return S_OK;
}

// Dromed.exe 0x0042E0E0: an existing, non-transient object of the right
// concreteness; with sub-partitions asked for, the first filter that
// claims the object decides.
int cObjectSystem::IsObjSavePartition(ObjID obj, eObjPartition partition)
{
    eObjPartition subparts;
    int i;

    if (!Exists(obj) || ObjIsTransient(obj))
        return FALSE;
    if (obj < 0) {
        if ((partition & kObjPartAbstract) == 0)
            return FALSE;
    } else if (obj > 0) {
        if ((partition & kObjPartConcrete) == 0)
            return FALSE;
    }
    subparts = partition & kObjConcreteSubparts;
    if (subparts == 0)
        return TRUE;
    for (i = 0; i < 8; ++i) {
        if (m_SubPartFilters[i].func != NULL && m_SubPartFilters[i].func(obj, &m_SubPartFilters[i]))
            return ((kObjPartConcrete << i) & subparts) != 0;
    }
    return FALSE;
}

// Dromed.exe 0x0042E180
int cObjectSystem::IsObjLoadPartition(ObjID obj, eObjPartition partition)
{
    if (!Exists(obj))
        return FALSE;
    if (obj < 0 && (partition & kObjPartAbstract) == 0)
        return FALSE;
    if (obj > 0 && (partition & kObjPartConcrete) == 0)
        return FALSE;
    return TRUE;
}

// Dromed.exe 0x0042E1D0: the concreteness bit and the first sub-partition
// whose filter claims the object.
eObjPartition cObjectSystem::ObjDefaultPartition(ObjID obj)
{
    eObjPartition result = 0, bit;
    int i;

    if (obj < 0)
        result = kObjPartAbstract;
    else if (obj > 0)
        result = kObjPartConcrete;
    for (i = 0; i < 8; ++i) {
        bit = kObjPartConcrete << i;
        if ((kObjConcreteSubparts & bit) != 0 && m_SubPartFilters[i].func != NULL &&
            m_SubPartFilters[i].func(obj, &m_SubPartFilters[i]))
            return result | bit;
    }
    return result;
}

// Dromed.exe 0x0042E250
ObjID cObjectSystem::RemapOnLoad(ObjID obj)
{
    return ObjRemapOnLoad(obj);
}

// Dromed.exe 0x0042E260: S_FALSE when no sub-partition bit is given.
HRESULT cObjectSystem::SetSubPartitionFilter(eObjPartition subpartition, const sObjPartitionFilter *filter)
{
    int i;

    subpartition &= ~kObjParts;
    if (subpartition == 0)
        return S_FALSE;
    for (i = 0; i < 8; ++i) {
        if ((subpartition & (kObjPartConcrete << i)) != 0)
            m_SubPartFilters[i] = *filter;
    }
    return S_OK;
}

// Dromed.exe 0x0042E2B0
ObjID BeginObjectCreate(ObjID archetype, eObjConcreteness concrete)
{
    IObjectSystem *objSys = AppGetObj(IObjectSystem);
    ObjID obj = objSys->BeginCreate(archetype, concrete);

    SafeRelease(objSys);
    return obj;
}

// Dromed.exe 0x0042E2E0
void EndObjectCreate(ObjID obj)
{
    IObjectSystem *objSys = AppGetObj(IObjectSystem);

    objSys->EndCreate(obj);
    SafeRelease(objSys);
}

// Dromed.exe 0x0042E310
int ObjectExists(ObjID obj)
{
    IObjectSystem *objSys = AppGetObj(IObjectSystem);
    int exists = objSys->Exists(obj);

    SafeRelease(objSys);
    return exists;
}
