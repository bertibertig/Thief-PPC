// Thief PPC: src\object\linkman.cpp: the link manager. It owns every
// relation: an array indexed by RelationID (the null relation at 0 and in
// the slots of removed ones) and a caseless name table. It keeps the
// query databases that answer ILinkManager::Query over every relation,
// the locks that defer link deaths, and the table that maps the relation
// IDs of a loaded file to the running ones ("Relations" block).

#include "linkman.h"

#include "aggmemb.h"
#include "appagg.h"
#include "dynarray.h"
#include "hashpp.h"
#include "hashset.h"
#include "linkdb.h"
#include "linkqdb.h"
#include "linkstor.h"
#include "lnkquery.h"
#include "relation.h"
#include "tagfile.h"
#include "thief_platform.h"

IRelation *CreateNullRelation();

ILinkManagerInternal *g_pLinkMan;

// The relations by name (101 buckets).
class cRelationTable : public cHashSet<IRelation *, const char *, cCaselessStringHashFunctions> {
public:
    cRelationTable() : cHashSet<IRelation *, const char *, cCaselessStringHashFunctions>(101) {}

protected:
    virtual tHashSetKey GetKey(tHashSetNode node) const { return (tHashSetKey)((IRelation *)node)->Describe()->name; }
};

// The databases that answer one query case for ILinkManager::Query.
struct sQueryDBEntry {
    ILinkQueryDatabase *db;
    int count;
};

// The partitions with a relation ID map (link partitions 0..2).
enum { kLinkArrayRemapParts = 3 };

typedef cHashTable<long, int, cScalarHashFunctions<long> > cLinkSerialTable;

class cLinkManager : public ILinkManagerInternal {
public:
    cLinkManager(IUnknown *outer);
    virtual ~cLinkManager() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual IRelation *GetRelation(RelationID id);
    virtual IRelation *GetRelationNamed(const char *name);
    virtual HRESULT Notify(eRelationNotifyMsg msg, RelationNotifyData data);
    // Dromed.exe 0x004EB640
    virtual HRESULT IterStart(sRelationIter *iter)
    {
        iter->relid = 0;
        return S_OK;
    }
    virtual int IterNext(sRelationIter *iter, RelationID *id);
    // Folded "return 0" in 1.37.
    virtual HRESULT IterStop(sRelationIter *) { return S_OK; }
    virtual LinkID Add(ObjID source, ObjID dest, RelationID id);
    virtual LinkID AddFull(ObjID source, ObjID dest, RelationID id, void *data);
    virtual HRESULT Remove(LinkID id);
    virtual int Get(LinkID id, sLink *out);
    virtual HRESULT SetData(LinkID id, void *data);
    virtual void *GetData(LinkID id);
    virtual ILinkQuery *Query(ObjID source, ObjID dest, RelationID id);
    virtual LinkID RemapOnLoad(LinkID id);
    virtual LinkID GetSingleLink(RelationID id, ObjID source, ObjID dest);
    virtual int AnyLinks(RelationID id, ObjID source, ObjID dest);
    virtual RelationID AddRelation(IRelation *relation);
    virtual HRESULT RemoveRelation(RelationID id);
    virtual HRESULT ReplaceRelation(RelationID id, IRelation *relation);
    virtual HRESULT AddQueryDB(ILinkQueryDatabase *db, ulong cases);
    virtual HRESULT RemoveQueryDB(ILinkQueryDatabase *db, ulong cases);
    virtual int Lock();
    virtual HRESULT Unlock(int lock);
    // Dromed.exe 0x004EAD50
    virtual long GetLockCount() { return m_nLocks; }

    virtual int LinkValid(LinkID id, int lock);
    virtual HRESULT LinkBirth(LinkID id);
    virtual int LinkDeath(LinkID id);

private:
    HRESULT Init();
    HRESULT End();
    void save_relation_ids(ITagFile *file, ulong partition);
    void load_relation_ids(ITagFile *file, ulong partition);

    // Dromed.exe 0x004EA1A0
    static HRESULT ControlInit(void *man) { return ((cLinkManager *)man)->Init(); }
    // Dromed.exe 0x004EA1C0
    static HRESULT ControlEnd(void *man) { return ((cLinkManager *)man)->End(); }
    // Dromed.exe 0x004EA1E0
    static HRESULT ControlRelease(void *man)
    {
        delete (cLinkManager *)man;
        return S_OK;
    }

    IUnknown *m_pOuter;                                     // +0x04
    cRelationTable m_Table;                                 // +0x14
    cDynArray<IRelation *> m_Rels;                          // +0x28, by ID
    cDynArray<RelationID> m_Remap[kLinkArrayRemapParts];    // +0x30, by partition
    IRelation *m_pNull;                                     // +0x48
    cDynArray<sQueryDBEntry> m_CaseDBs[kRelationNumQueryCases]; // +0x4C
    int m_Serial;                                           // +0x6C
    int m_MaxBirth;                                         // +0x70, -1: none
    int m_MinDeath;                                         // +0x74, -1: none
    long m_nLocks;                                          // +0x78
    cLinkSerialTable m_Births;                              // +0x7C
    cLinkSerialTable m_Deaths;                              // +0x98
    int m_bFlushing;                                        // +0xB4
};

// Dromed.exe 0x004EA210: the null relation takes ID 0, so real IDs start
// at 1.
cLinkManager::cLinkManager(IUnknown *outer)
    : m_pOuter(outer), m_pNull(CreateNullRelation()), m_Serial(0), m_MaxBirth(-1), m_MinDeath(-1), m_nLocks(0),
      m_bFlushing(FALSE)
{
    sAggAddInfo info[2];

    m_Rels.Append(m_pNull);
    if (outer != NULL) {
        info[0].pID = &IID_ILinkManager;
        info[0].pszName = "IID_ILinkManager";
        info[0].pAggregated = this;
        info[0].pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, ControlInit, ControlEnd,
                                                         NULL);
        info[0].controlPriority = 0x4000;
        info[0].pControlConstraints = NULL;
        info[1].pID = &IID_ILinkManagerInternal;
        info[1].pszName = "IID_ILinkManagerInternal";
        info[1].pAggregated = this;
        info[1].pControl = NULL;
        info[1].controlPriority = 0;
        info[1].pControlConstraints = NULL;
        AddToAggregate(outer, info, 2);
        info[0].pControl->Release();
    }
}

// Dromed.exe 0x004EC2D0
HRESULT cLinkManager::Init()
{
    g_pLinkMan = this;
    LinkDatabases::SetDBs(MakeLinkDatabases());
    return S_OK;
}

// Dromed.exe 0x004EC2F0: every relation goes, whatever else holds it.
HRESULT cLinkManager::End()
{
    IRelation *rel;
    RelationID id;

    for (id = 1; (uint)id < m_Rels.Size(); ++id) {
        rel = m_Rels[id];
        if (rel == m_pNull)
            continue;
        rel->AddRef();
        RemoveRelation(id);
        if (rel->Release() > 0) {
            while (rel->Release() != 0) {
            }
        }
    }
    while (m_pNull->Release() != 0) {
    }
    m_pNull = NULL;
    g_pLinkMan = NULL;
    delete LinkDatabases::DBs();
    LinkDatabases::SetDBs(NULL);
    return S_OK;
}

// Dromed.exe 0x004EA4E0: names are unique (0: taken).
RelationID cLinkManager::AddRelation(IRelation *relation)
{
    if (m_Table.Search(relation->Describe()->name) != NULL)
        return RELID_NULL;
    m_Table.Insert(relation);
    relation->AddRef();
    return (RelationID)m_Rels.Append(relation);
}

// Dromed.exe 0x004EA5A0
HRESULT cLinkManager::ReplaceRelation(RelationID id, IRelation *relation)
{
    IRelation *old = m_Rels[id];

    m_Table.RemoveByKey(old->Describe()->name);
    m_Table.Insert(relation);
    relation->AddRef();
    m_Rels[id] = relation;
    old->Release();
    return S_OK;
}

// Dromed.exe 0x004EA700: the null relation takes the slot.
HRESULT cLinkManager::RemoveRelation(RelationID id)
{
    IRelation *rel = m_Rels[id];

    if (rel == m_pNull)
        return E_FAIL;
    m_Table.RemoveByKey(rel->Describe()->name);
    m_Rels[id] = m_pNull;
    m_pNull->AddRef();
    rel->Release();
    return S_OK;
}

// Dromed.exe 0x004EA850
HRESULT cLinkManager::AddQueryDB(ILinkQueryDatabase *db, ulong cases)
{
    sQueryDBEntry entry;
    int qcase;
    uint i;

    for (qcase = 0; qcase < kRelationNumQueryCases; ++qcase) {
        if (!(cases & (1 << qcase)))
            continue;
        cDynArray<sQueryDBEntry> &dbs = m_CaseDBs[qcase];
        for (i = 0; i < dbs.Size(); ++i) {
            if (dbs[i].db == db)
                break;
        }
        if (i < dbs.Size())
            ++dbs[i].count;
        else {
            entry.db = db;
            entry.count = 1; // port: 0 in 1.37 (see RemoveQueryDB)
            dbs.Append(entry);
        }
    }
    return S_OK;
}

// Dromed.exe 0x004EA950. Port fix: 1.37 starts a new entry at count 0,
// so a database added once stays in after its removal (at -1), and the
// private database of a removed relation is queried after it is gone;
// a database added twice went out with the first removal.
HRESULT cLinkManager::RemoveQueryDB(ILinkQueryDatabase *db, ulong cases)
{
    int qcase;
    uint i;

    for (qcase = 0; qcase < kRelationNumQueryCases; ++qcase) {
        if (!(cases & (1 << qcase)))
            continue;
        cDynArray<sQueryDBEntry> &dbs = m_CaseDBs[qcase];
        for (i = 0; i < dbs.Size(); ++i) {
            if (dbs[i].db == db) {
                if (--dbs[i].count == 0)
                    dbs.DeleteItem(i);
                break;
            }
        }
    }
    return S_OK;
}

// Dromed.exe 0x004EAAA0
int cLinkManager::Lock()
{
    if (++m_nLocks > 63)
        ThiefLog("Warning: link manager lock count is %ld\n", m_nLocks);
    return ++m_Serial;
}

// Dromed.exe 0x004EAAE0: the last lock removes the links that died under
// the locks.
HRESULT cLinkManager::Unlock(int)
{
    int handle;

    if (m_nLocks == 1) {
        m_bFlushing = TRUE;
        while (m_Deaths.nElems() > 0) {
            for (handle = m_Deaths.IterFirst(); handle != -1; handle = m_Deaths.IterNext(handle)) {
                LinkID id = m_Deaths.IterKey(handle);

                Remove(id);
                m_Deaths.Delete(id);
            }
        }
        m_Deaths.Clear(kHashDefaultSize);
        m_Births.Clear(kHashDefaultSize);
        m_Serial = 0;
        m_bFlushing = FALSE;
        m_MaxBirth = -1;
        m_MinDeath = -1;
    }
    --m_nLocks;
    return S_OK;
}

// Dromed.exe 0x004EAD60: under a lock the link stays until the last lock
// goes.
int cLinkManager::LinkDeath(LinkID id)
{
    if (m_nLocks == 0 || (m_nLocks == 1 && m_bFlushing))
        return FALSE;
    if (m_MinDeath == -1 || m_Serial < m_MinDeath)
        m_MinDeath = m_Serial;
    m_Deaths.Set(id, m_Serial);
    return TRUE;
}

// Dromed.exe 0x004EB030
HRESULT cLinkManager::LinkBirth(LinkID id)
{
    if (m_nLocks == 0)
        return S_OK;
    m_Births.Set(id, m_Serial);
    if (m_Serial > m_MaxBirth)
        m_MaxBirth = m_Serial;
    return S_OK;
}

// Dromed.exe 0x004EB2E0: a query under lock sees neither the links that
// died before it took the lock nor the ones born after.
int cLinkManager::LinkValid(LinkID id, int lock)
{
    int serial;

    if (m_MinDeath != -1 && m_MinDeath < lock && m_Deaths.Lookup(id, &serial) && serial < lock)
        return FALSE;
    if (m_MaxBirth != -1 && lock <= m_MaxBirth && m_Births.Lookup(id, &serial) && lock <= serial)
        return FALSE;
    return TRUE;
}

// Dromed.exe 0x004EB4A0: a negative ID is the inverse relation; unknown
// IDs give the null relation.
IRelation *cLinkManager::GetRelation(RelationID id)
{
    IRelation *rel;

    if (id < 0) {
        rel = GetRelation(-id);
        IRelation *inverse = rel->Inverse();
        rel->Release();
        return inverse;
    }
    rel = (uint)id < m_Rels.Size() ? m_Rels[id] : m_pNull;
    rel->AddRef();
    return rel;
}

// Dromed.exe 0x004EB550: "~" before the name asks for the inverse.
IRelation *cLinkManager::GetRelationNamed(const char *name)
{
    static const char kInverse[] = "~";
    int inverse = FALSE;
    IRelation *rel;

    while (strncasecmp(kInverse, name, sizeof(kInverse) - 1) == 0) {
        name += sizeof(kInverse) - 1;
        inverse = TRUE;
    }
    rel = m_Table.Search(name);
    if (rel == NULL)
        rel = m_pNull;
    if (!inverse) {
        rel->AddRef();
        return rel;
    }
    return rel->Inverse();
}

// Dromed.exe 0x004EB660
int cLinkManager::IterNext(sRelationIter *iter, RelationID *id)
{
    while ((uint)++iter->relid < m_Rels.Size()) {
        if (m_Rels[iter->relid] != m_pNull) {
            *id = iter->relid;
            return TRUE;
        }
    }
    return FALSE;
}

// Dromed.exe 0x004EB6F0: a reset drops the relation ID maps, a load reads
// them; then every relation hears the message.
HRESULT cLinkManager::Notify(eRelationNotifyMsg msg, RelationNotifyData data)
{
    int part;
    uint i;

    switch (msg & 0x800000FF) {
    case kObjNotifyReset:
        for (part = 0; part < kLinkArrayRemapParts; ++part)
            m_Remap[part].SetEmpty();
        ClearLinkMappingTable();
        break;
    case kObjNotifyLoad:
        load_relation_ids((ITagFile *)data, msg & 0xFF00);
        break;
    case kObjNotifySave:
        save_relation_ids((ITagFile *)data, msg & 0xFF00);
        break;
    }
    for (i = 1; i < m_Rels.Size(); ++i)
        m_Rels[i]->Notify(msg, data);
    return S_OK;
}

// Dromed.exe 0x004EB7D0
LinkID cLinkManager::Add(ObjID source, ObjID dest, RelationID id)
{
    IRelation *rel = GetRelation(id);
    LinkID link = rel->Add(source, dest);

    rel->Release();
    return link;
}

// Dromed.exe 0x004EB810
LinkID cLinkManager::AddFull(ObjID source, ObjID dest, RelationID id, void *data)
{
    IRelation *rel = GetRelation(id);
    LinkID link = rel->AddFull(source, dest, data);

    rel->Release();
    return link;
}

// Dromed.exe 0x004EB850
HRESULT cLinkManager::Remove(LinkID id)
{
    IRelation *rel = GetRelation(LINKID_RELATION(id));
    HRESULT result = rel->Remove(id);

    rel->Release();
    return result;
}

// Dromed.exe 0x004EB890
int cLinkManager::Get(LinkID id, sLink *out)
{
    IRelation *rel = GetRelation(LINKID_RELATION(id));
    int result = rel->Get(id, out);

    rel->Release();
    return result;
}

// Dromed.exe 0x004EB8E0
HRESULT cLinkManager::SetData(LinkID id, void *data)
{
    IRelation *rel = GetRelation(LINKID_RELATION(id));
    HRESULT result = rel->SetData(id, data);

    rel->Release();
    return result;
}

// Dromed.exe 0x004EB930
void *cLinkManager::GetData(LinkID id)
{
    IRelation *rel = GetRelation(LINKID_RELATION(id));
    void *data = rel->GetData(id);

    rel->Release();
    return data;
}

// Dromed.exe 0x004EB970
LinkID cLinkManager::GetSingleLink(RelationID id, ObjID source, ObjID dest)
{
    IRelation *rel = GetRelation(id);
    LinkID link = rel->GetSingleLink(source, dest);

    rel->Release();
    return link;
}

// Dromed.exe 0x004EB9B0
int cLinkManager::AnyLinks(RelationID id, ObjID source, ObjID dest)
{
    IRelation *rel = GetRelation(id);
    int result = rel->AnyLinks(source, dest);

    rel->Release();
    return result;
}

// The links of every relation: the queries of the databases that serve
// the query case, one after the other.
class cAllQuery : public cBaseLinkQuery {
public:
    cAllQuery(ObjID source, ObjID dest) : cBaseLinkQuery(-1), m_Current(0), m_Source(source), m_Dest(dest) {}
    virtual ~cAllQuery();

    // Dromed.exe 0x004EB9F0
    virtual int Done() { return m_Current >= m_Queries.Size(); }
    // Dromed.exe 0x004EBA10
    virtual HRESULT Link(sLink *link) { return m_Queries[m_Current]->Link(link); }
    // Dromed.exe 0x004EBC70
    virtual LinkID ID() { return m_Queries[m_Current]->ID(); }
    // Dromed.exe 0x004EBCB0
    virtual void *Data() { return m_Queries[m_Current]->Data(); }
    virtual HRESULT Next();
    virtual ILinkQuery *Inverse();

    void Push(ILinkQuery *query) { m_Queries.Append(query); }
    void Skip();
    int GetLock() const { return m_Lock; }

private:
    uint m_Current;                   // +0x10
    cDynArray<ILinkQuery *> m_Queries; // +0x14
    ObjID m_Source;                   // +0x1C
    ObjID m_Dest;                     // +0x20
};

// Dromed.exe 0x004EBCF0
cAllQuery::~cAllQuery()
{
    uint i;

    for (i = 0; i < m_Queries.Size(); ++i) {
        SafeRelease(m_Queries[i]);
        m_Queries[i] = NULL;
    }
}

// Dromed.exe 0x004EBA60: on to the first query with links left.
void cAllQuery::Skip()
{
    while (m_Current < m_Queries.Size() && m_Queries[m_Current]->Done())
        ++m_Current;
}

// Dromed.exe 0x004EBB00
HRESULT cAllQuery::Next()
{
    if (Done())
        return E_FAIL;
    m_Queries[m_Current]->Next();
    if (m_Queries[m_Current]->Done())
        Skip();
    return S_OK;
}

// Dromed.exe 0x004EBBA0: the inverses of the queries still to go.
ILinkQuery *cAllQuery::Inverse()
{
    cAllQuery *inverse = new cAllQuery(m_Dest, m_Source);
    uint i;

    for (i = m_Current; i < m_Queries.Size(); ++i)
        inverse->Push(m_Queries[i]->Inverse());
    return inverse;
}

// Dromed.exe 0x004EBDD0: with flavor 0 the query runs over every
// relation, in the databases of the query case and, turned around, in
// those of the opposite case.
ILinkQuery *cLinkManager::Query(ObjID source, ObjID dest, RelationID id)
{
    static const int kInverseCase[kRelationNumQueryCases] = { kRelationNoneKnown, kRelationDestKnown,
                                                              kRelationSourceKnown, kRelationBothKnown };
    cAllQuery *query;
    ILinkQuery *sub;
    IRelation *rel;
    int qcase;
    uint i;

    if (id != RELID_WILDCARD) {
        rel = GetRelation(id);
        sub = rel->Query(source, dest);
        SafeRelease(rel);
        return sub;
    }
    qcase = (source != LINKOBJ_WILDCARD) | (dest != LINKOBJ_WILDCARD ? 2 : 0);
    query = new cAllQuery(source, dest);
    cDynArray<sQueryDBEntry> &dbs = m_CaseDBs[qcase];
    for (i = 0; i < dbs.Size(); ++i)
        query->Push(dbs[i].db->QueryComplex(source, dest, RELID_WILDCARD, query->GetLock()));
    cDynArray<sQueryDBEntry> &inverseDBs = m_CaseDBs[kInverseCase[qcase]];
    for (i = 0; i < inverseDBs.Size(); ++i) {
        sub = inverseDBs[i].db->QueryComplex(dest, source, RELID_WILDCARD, query->GetLock());
        query->Push(sub->Inverse());
        SafeRelease(sub);
    }
    query->Skip();
    return query;
}

// Dromed.exe 0x004EC010: the running relation of a loaded link's flavor
// (0: unknown).
LinkID cLinkManager::RemapOnLoad(LinkID id)
{
    cDynArray<RelationID> &remap = m_Remap[LINKID_PARTITION(id)];
    RelationID flavor = LINKID_RELATION(id), mapped;
    int inverse = flavor < 0;

    if (inverse)
        flavor = -flavor;
    if ((uint)flavor >= remap.Size())
        return LINKID_NULL;
    mapped = remap[flavor];
    if (mapped == RELID_NULL)
        return LINKID_NULL;
    if (inverse)
        mapped = -mapped;
    return LINKID_MAKE2(mapped, id);
}

static const TagFileTag kRelationsTag = { "Relations" };
static const TagVersion kRelationsVersion = { 1, 0 };

// Dromed.exe 0x004EC0B0: the names in ID order, 32 bytes each.
void cLinkManager::save_relation_ids(ITagFile *file, ulong)
{
    TagVersion version = kRelationsVersion;
    uint i;

    if (file->OpenBlock(&kRelationsTag, &version) < 0)
        return;
    for (i = 1; i < m_Rels.Size(); ++i)
        file->Write(m_Rels[i]->Describe()->name, sizeof(((sRelationDesc *)0)->name));
    file->CloseBlock();
}

// Dromed.exe 0x004EC140: the file's relation i is the running relation of
// the same name, in each partition the load covers.
void cLinkManager::load_relation_ids(ITagFile *file, ulong partition)
{
    static const ulong kPartMasks[kLinkArrayRemapParts] = { kObjPartAbstract, kObjPartMission, kObjPartTerrain };
    TagVersion version = kRelationsVersion;
    char name[sizeof(((sRelationDesc *)0)->name)];
    IRelation *rel;
    RelationID id;
    uint i;
    int part;

    if (file->OpenBlock(&kRelationsTag, &version) < 0)
        return;
    for (i = 1; file->TellFromEnd() != 0; ++i) {
        file->Read(name, sizeof(name));
        name[sizeof(name) - 1] = '\0'; // port
        rel = m_Table.Search(name);
        if (rel == NULL || rel == m_pNull)
            continue;
        id = rel->GetID();
        for (part = 0; part < kLinkArrayRemapParts; ++part) {
            if (!(kPartMasks[part] & partition))
                continue;
            cDynArray<RelationID> &remap = m_Remap[part];
            while (remap.Size() <= i)
                remap.Append(RELID_NULL);
            remap[i] = id;
        }
    }
    file->CloseBlock();
}

// Dromed.exe 0x004EC3B0
HRESULT LinkManagerCreate()
{
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);

    return new cLinkManager(outer) != NULL ? S_OK : E_FAIL;
}
