// Thief PPC: src\object\relation.cpp: the standard relation, and the
// functions that make relations.
//
// Left out: the link edit traits made for the editor (IObjEditors) in
// Init, and SendLinkMsg (0x004EFE40), which sends link changes in a
// network game.

#include "relation.h"

#include "appagg.h"
#include "iobjsys.h"
#include "linkman.h"
#include "linkqdb.h"
#include "linkstor.h"
#include "lnkquery.h"
#include "thief_platform.h"

DEFINE_LG_GUID(IID_IRelation, 0x313);

ILinkDataStore *CreateManagedLinkDataStore(ulong size);
IUnknown *CreateLinkArrayDelegate();
ILinkQueryDatabase *CreateKnownSourceLinkQueryDatabase();
ILinkQueryDatabase *CreateKnownDestLinkQueryDatabase();
ILinkQueryDatabase *CreateBothKnownLinkQueryDatabase();
ILinkQueryDatabase *SharedKnownSourceLinkQueryDatabase();
ILinkQueryDatabase *SharedKnownDestLinkQueryDatabase();
ILinkQueryDatabase *SharedBothKnownLinkQueryDatabase();
IRelation *CreateInverseRelation(IRelation *relation);

// Dromed.exe 0x004EF210
HRESULT cUnknownRelation::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IRelation) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x004EF270
ULONG cUnknownRelation::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x007DCC5C
IObjectSystem *cBaseRelation::gmObjSys;

// Part of Dromed.exe 0x004EF7A0: the relation gets its ID from the link
// manager.
cBaseRelation::cBaseRelation(const sRelationDesc &desc, const sRelationDataDesc &ddesc)
    : m_Desc(desc), m_DataDesc(ddesc)
{
    m_ID = g_pLinkMan->AddRelation(this);
}

// Dromed.exe 0x004EF2D0: a directionless relation is its own inverse.
IRelation *cBaseRelation::Inverse()
{
    if (m_Desc.flags & kRelationDirectionless) {
        AddRef();
        return this;
    }
    return CreateInverseRelation(this);
}

// Dromed.exe 0x004EF310
HRESULT cBaseRelation::Listen(ulong interests, RelationListenFunc func, void *data)
{
    sListener listener;

    listener.interests = interests;
    listener.func = func;
    listener.data = data;
    m_Listeners.Append(listener);
    return S_OK;
}

// Dromed.exe 0x004EF370: each listener sees the message's bits it asked
// for.
void cBaseRelation::CallListeners(ulong msg, LinkID id, const sLink *link)
{
    sRelationListenMsg message;
    uint i;

    message.id = id;
    memset(&message.link, 0, sizeof(message.link));
    if (link == NULL)
        Get(id, &message.link);
    else
        message.link = *link;
    for (i = 0; i < m_Listeners.Size(); ++i) {
        message.type = msg & m_Listeners[i].interests;
        if (message.type != 0)
            m_Listeners[i].func(&message, m_Listeners[i].data);
    }
}

// Dromed.exe 0x004EF430: the one link between source and dest (a warning
// lists them if there are more).
LinkID cBaseRelation::GetSingleLink(ObjID source, ObjID dest)
{
    ILinkQuery *query = Query(source, dest);
    LinkID result = LINKID_NULL;
    sLink link;

    if (!query->Done()) {
        result = query->ID();
        query->Next();
        if (!query->Done()) {
            SafeRelease(query);
            query = Query(source, dest);
            ThiefLog("ERROR: Caller expecting a singleton link on (%s [%d --> %d])\n", m_Desc.name, source, dest);
            ThiefLog("   Actual links were:\n");
            for (; !query->Done(); query->Next()) {
                query->Link(&link);
                ThiefLog("      %d --> %d\n", link.source, link.dest);
            }
            CriticalMsg(LogFmt("Singleton link expected (%s [%d --> %d]) [%d]", m_Desc.name, source, dest, result),
                        "r:\\prj\\campatch\\skup\\campatch\\src\\relation.cpp", 0x99);
        }
    }
    SafeRelease(query);
    return result;
}

// Dromed.exe 0x004EF530
int cBaseRelation::AnyLinks(ObjID source, ObjID dest)
{
    ILinkQuery *query = Query(source, dest);
    int done = query->Done();

    SafeRelease(query);
    return !done;
}

// Dromed.exe 0x004EF5B0
cLinkQueryDatabaseSet::cLinkQueryDatabaseSet(ILinkQueryDatabase *none, ILinkQueryDatabase *source,
                                             ILinkQueryDatabase *dest, ILinkQueryDatabase *both)
{
    DBs[kRelationNoneKnown] = none;
    DBs[kRelationSourceKnown] = source != NULL ? source : none;
    DBs[kRelationDestKnown] = dest != NULL ? dest : none;
    DBs[kRelationBothKnown] = both != NULL ? both : DBs[kRelationSourceKnown];
    Init();
}

// Dromed.exe 0x004EF5F0
cLinkQueryDatabaseSet::cLinkQueryDatabaseSet(const cLinkQueryDatabaseSet &other)
{
    int i;

    for (i = 0; i < kRelationNumQueryCases; ++i)
        DBs[i] = other.DBs[i];
    Init();
}

// Dromed.exe 0x004EF570
void cLinkQueryDatabaseSet::Init()
{
    int i;

    for (i = 0; i < kRelationNumQueryCases; ++i)
        DBs[i]->AddRef();
}

// Dromed.exe 0x004EF590
cLinkQueryDatabaseSet::~cLinkQueryDatabaseSet()
{
    int i;

    for (i = 0; i < kRelationNumQueryCases; ++i)
        DBs[i]->Release();
}

// Dromed.exe 0x004EF7A0
cStandardRelation::cStandardRelation(const sRelationDesc &desc, const sRelationDataDesc &ddesc, IUnknown *store,
                                     const cLinkQueryDatabaseSet &DBs, ILinkDataStore *datastore)
    : cBaseRelation(desc, ddesc), m_DBs(DBs), m_pStore(NULL), m_pDataStore(NULL)
{
    store->QueryInterface(&IID_ILinkStore, (void **)&m_pStore);
    if (datastore == NULL)
        m_pDataStore = CreateManagedLinkDataStore(ddesc.size);
    else
        datastore->QueryInterface(&IID_ILinkDataStore, (void **)&m_pDataStore);
    Init();
}

// Dromed.exe 0x004EF620: the stores and databases learn the ID, and the
// link manager the databases (for queries over every relation).
void cStandardRelation::Init()
{
    int i;

    m_pStore->AddRelation(m_ID);
    m_pDataStore->AddRelation(m_ID);
    for (i = 0; i < kRelationNumQueryCases; ++i) {
        m_DBs.DBs[i]->AddRelation(m_ID);
        g_pLinkMan->AddQueryDB(m_DBs.DBs[i], 1 << i);
    }
    if (gmObjSys == NULL) {
        gmObjSys = AppGetObj(IObjectSystem);
        if (gmObjSys == NULL)
            CriticalMsg("gmObjSys", "r:\\prj\\campatch\\skup\\campatch\\src\\relation.cpp", 0xF0);
    }
}

// Dromed.exe 0x004EF860
cStandardRelation::~cStandardRelation()
{
    int i;

    if (g_pLinkMan != NULL) {
        for (i = 0; i < kRelationNumQueryCases; ++i)
            g_pLinkMan->RemoveQueryDB(m_DBs.DBs[i], 1 << i);
    }
    m_pStore->Release();
    m_pDataStore->Release();
}

// Dromed.exe 0x004EF8F0
HRESULT cStandardRelation::SetID(RelationID id)
{
    int i;

    m_pStore->RemoveRelation(m_ID);
    m_pDataStore->RemoveRelation(m_ID);
    for (i = 0; i < kRelationNumQueryCases; ++i)
        m_DBs.DBs[i]->RemoveRelation(m_ID);
    m_ID = id;
    m_pStore->AddRelation(m_ID);
    m_pDataStore->AddRelation(m_ID);
    for (i = 0; i < kRelationNumQueryCases; ++i)
        m_DBs.DBs[i]->AddRelation(m_ID);
    return S_OK;
}

// Dromed.exe 0x004EF980
LinkID cStandardRelation::Add(ObjID source, ObjID dest)
{
    return AddFull(source, dest, NULL);
}

// Dromed.exe 0x004EF9A0
LinkID cStandardRelation::AddFull(ObjID source, ObjID dest, void *data)
{
    ulong msg = kListenLinkBirth;
    LinkID id;
    sLink link;
    int i;

    if (source == OBJ_NULL || dest == OBJ_NULL)
        CriticalMsg("source != OBJ_NULL && dest != OBJ_NULL", "r:\\prj\\campatch\\skup\\campatch\\src\\relation.cpp",
                    0x14F);
    link.source = source;
    link.dest = dest;
    link.flavor = m_ID;
    id = m_pStore->Add(&link);
    m_pDataStore->Add(id);
    if (data != NULL) {
        m_pDataStore->Set(id, data);
        msg |= kListenLinkModify;
    }
    for (i = 0; i < kRelationNumQueryCases; ++i)
        m_DBs.DBs[i]->Add(id, &link);
    g_pLinkMan->LinkBirth(id);
    CallListeners(msg, id, &link);
    return id;
}

// Dromed.exe 0x004EFA70: under a lock the link dies when the last lock
// goes.
HRESULT cStandardRelation::Remove(LinkID id)
{
    sLink link;
    int i;

    if (g_pLinkMan->LinkDeath(id))
        return S_OK;
    if (!Get(id, &link))
        return S_FALSE;
    CallListeners(kListenLinkDeath, id, &link);
    for (i = 0; i < kRelationNumQueryCases; ++i)
        m_DBs.DBs[i]->Remove(id, &link);
    m_pDataStore->Remove(id);
    HRESULT result = m_pStore->Remove(id);
    CallListeners(kListenLinkPostMortem, id, &link);
    return result;
}

// Dromed.exe 0x004EFB20
int cStandardRelation::Get(LinkID id, sLink *out)
{
    return m_pStore->Get(id, out);
}

// Dromed.exe 0x004EFB40
HRESULT cStandardRelation::SetData(LinkID id, void *data)
{
    m_pDataStore->Set(id, data);
    CallListeners(kListenLinkModify, id, NULL);
    return S_OK;
}

// Dromed.exe 0x004EFB70: with kRelationDataAutoCreate a link without
// data gets zeroed data first.
void *cStandardRelation::GetData(LinkID id)
{
    void *data = m_pDataStore->Get(id), *blank;

    if (data == NULL && (m_DataDesc.flags & kRelationDataAutoCreate)) {
        blank = operator new(m_DataDesc.size);
        memset(blank, 0, m_DataDesc.size);
        SetData(id, blank);
        operator delete(blank);
        data = m_pDataStore->Get(id);
    }
    return data;
}

// Dromed.exe 0x004EFBE0
ILinkQuery *cStandardRelation::Query(ObjID source, ObjID dest)
{
    int which = (source != LINKOBJ_WILDCARD ? kRelationSourceKnown : 0) | (dest != LINKOBJ_WILDCARD ? kRelationDestKnown : 0);

    return m_DBs.DBs[which]->Query(source, dest, m_ID);
}

// Dromed.exe 0x004EFC20
HRESULT cStandardRelation::Notify(eRelationNotifyMsg msg, RelationNotifyData data)
{
    ILinkQuery *query;
    sLink link;
    int i;

    switch (NOTIFY_MSG(msg)) {
    case kObjNotifyDelete:
        // Every link from and to the object.
        query = Query((ObjID)(long)data, LINKOBJ_WILDCARD);
        for (; !query->Done(); query->Next())
            Remove(query->ID());
        SafeRelease(query);
        query = Query(LINKOBJ_WILDCARD, (ObjID)(long)data);
        for (; !query->Done(); query->Next())
            Remove(query->ID());
        SafeRelease(query);
        break;
    case kObjNotifyReset:
        m_pDataStore->Reset(m_ID);
        for (i = 0; i < kRelationNumQueryCases; ++i)
            m_DBs.DBs[i]->Reset(m_ID);
        m_pStore->Reset(m_ID);
        break;
    case kObjNotifyLoad:
        if (!(m_Desc.flags & kRelationTransient)) {
            m_pStore->Load(m_ID, (ITagFile *)data, (int)msg);
            m_pDataStore->Load(m_ID, (ITagFile *)data, (int)msg);
        }
        break;
    case kObjNotifySave:
        if (!(m_Desc.flags & kRelationTransient)) {
            m_pStore->Save(m_ID, (ITagFile *)data, (int)msg);
            m_pDataStore->Save(m_ID, (ITagFile *)data, (int)msg);
        }
        break;
    case kObjNotifyPostLoad:
        // The databases learn the loaded links.
        query = m_pStore->GetAll(m_ID);
        for (; !query->Done(); query->Next()) {
            query->Link(&link);
            for (i = 0; i < kRelationNumQueryCases; ++i)
                m_DBs.DBs[i]->Add(query->ID(), &link);
        }
        SafeRelease(query);
        break;
    }
    return S_OK;
}

// Dromed.exe 0x004EFF90: the query databases of qcases come from the
// shared by-object tables, or are the relation's own where
// PrivateQDatabase(qcases) says so. A relation that knows sources (or
// both ends) always gets a private source database.
IRelation *CreateRelationFromLinkStore(const sRelationDesc *desc, const sRelationDataDesc *ddesc, IUnknown *store,
                                       ulong qcases)
{
    typedef ILinkQueryDatabase *(*tMakeDB)();
    static const tMakeDB privateDBs[] = { CreateKnownSourceLinkQueryDatabase, CreateKnownDestLinkQueryDatabase,
                                          CreateBothKnownLinkQueryDatabase };
    static const tMakeDB sharedDBs[] = { SharedKnownSourceLinkQueryDatabase, SharedKnownDestLinkQueryDatabase,
                                         SharedBothKnownLinkQueryDatabase };
    sCustomRelationDesc custom;
    IRelation *relation;
    ulong bit;
    int i;

    if (qcases & (kQCaseSetSourceKnown | kQCaseSetBothKnown))
        qcases |= PrivateQDatabase(kQCaseSetSourceKnown);
    memset(&custom, 0, sizeof(custom));
    custom.store = store;
    for (i = kRelationSourceKnown; i < kRelationNumQueryCases; ++i) {
        bit = 1 << i;
        if (qcases & bit) {
            if (qcases & PrivateQDatabase(bit))
                custom.DBs[i] = privateDBs[i - 1]();
            else
                custom.DBs[i] = sharedDBs[i - 1]();
        }
    }
    relation = CreateCustomRelation(desc, ddesc, &custom);
    for (i = 0; i < kRelationNumQueryCases; ++i)
        SafeRelease(custom.DBs[i]);
    return relation;
}

// Dromed.exe 0x004F0060
IRelation *CreateStandardRelation(const sRelationDesc *desc, const sRelationDataDesc *ddesc, ulong qcases)
{
    return CreateRelationFromLinkStore(desc, ddesc, NULL, qcases);
}

// Dromed.exe 0x004F0080: no store: a link array, which is also the
// database of the cases nobody else answers.
IRelation *CreateCustomRelation(const sRelationDesc *desc, const sRelationDataDesc *ddesc,
                                const sCustomRelationDesc *custom)
{
    IUnknown *store = custom->store;
    ILinkQueryDatabase *none = custom->DBs[kRelationNoneKnown];
    IRelation *relation;

    if (store == NULL)
        store = CreateLinkArrayDelegate();
    else
        store->AddRef();
    if (none == NULL)
        store->QueryInterface(&IID_ILinkQueryDatabase, (void **)&none);
    else
        none->AddRef();
    {
        cLinkQueryDatabaseSet DBs(none, custom->DBs[kRelationSourceKnown], custom->DBs[kRelationDestKnown],
                                  custom->DBs[kRelationBothKnown]);

        relation = new cStandardRelation(*desc, *ddesc, store, DBs, custom->datastore);
    }
    SafeRelease(store);
    SafeRelease(none);
    return relation;
}
