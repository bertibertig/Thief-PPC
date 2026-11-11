// Thief PPC: src\object\linkarry.cpp: the link array, its link store and
// query database, and the delegate object that hands both out for one
// array (made by CreateCustomRelation when no store is given).

#include "linkarry.h"

#include "linkman.h"
#include "linkqdb.h"
#include "linkstor.h"
#include "lnkquery.h"
#include "relation.h"

// Dromed.exe 0x004E6970
int LinkArray::InUse(LinkID id) const
{
    const cDynArray<sEntry> &entries = m_Entries[LINKID_PARTITION(id)];
    uint index = (uint)LINKID_IDX(id);

    if (index >= entries.Size())
        return FALSE;
    return entries[index].source != OBJ_NULL;
}

// Dromed.exe 0x004E69A0: links between abstract objects go to partition
// 0, the rest to 1; a free entry is reused first.
LinkID LinkArray::Add(ObjID source, ObjID dest)
{
    int part = source < 0 && dest < 0 ? kLinkGameSys : kLinkMission;
    cDynArray<sEntry> &entries = m_Entries[part];
    sEntry entry;
    long index;

    entry.source = source;
    entry.dest = dest;
    index = m_Free[part];
    if (index == -1)
        index = entries.Append(entry);
    else {
        m_Free[part] = entries[index].dest;
        entries[index] = entry;
    }
    return LINKID_MAKE(m_Relation, part, index);
}

// Dromed.exe 0x004E6AC0: the entry leaves the free list; entries between
// the old end and it join it.
void LinkArray::AddAtID(LinkID id, ObjID source, ObjID dest)
{
    int part = LINKID_PARTITION(id);
    cDynArray<sEntry> &entries = m_Entries[part];
    uint index = (uint)LINKID_IDX(id), size = entries.Size();
    long free;
    uint i;

    if (index < size) {
        if ((long)index == m_Free[part])
            m_Free[part] = entries[index].dest;
        else if (entries[index].source == OBJ_NULL) {
            for (free = m_Free[part]; free != -1; free = entries[free].dest) {
                if (entries[free].dest == (long)index) {
                    entries[free].dest = entries[index].dest;
                    break;
                }
            }
        }
    } else {
        if (size != index + 1)
            entries.SetSize(index + 1);
        for (i = index; i-- > size;) {
            entries[i].dest = m_Free[part];
            entries[i].source = OBJ_NULL;
            m_Free[part] = i;
        }
    }
    entries[index].source = source;
    entries[index].dest = dest;
}

// Dromed.exe 0x004E6D20
void LinkArray::Remove(LinkID id)
{
    int part = LINKID_PARTITION(id);
    uint index = (uint)LINKID_IDX(id);

    m_Entries[part][index].dest = m_Free[part];
    m_Entries[part][index].source = OBJ_NULL;
    m_Free[part] = index;
}

// Dromed.exe 0x004E6DA0
int LinkArray::SetRelation(RelationID id)
{
    if (m_Relation != RELID_NULL)
        return FALSE;
    m_Relation = id;
    return TRUE;
}

// Dromed.exe 0x004E6DC0
void LinkArray::Clear()
{
    int part;

    for (part = 0; part < kLinkArrayPartitions; ++part) {
        m_Entries[part].SetEmpty();
        m_Free[part] = -1;
    }
}

// Dromed.exe 0x004E6E10
LinkArray::Iterator::Iterator(LinkArray &array) : m_Array(array), m_Partition(0), m_Index(0)
{
    Skip();
}

// Dromed.exe 0x004E6E30: on to the next entry in use.
void LinkArray::Iterator::Skip()
{
    for (;;) {
        cDynArray<sEntry> &entries = m_Array.m_Entries[m_Partition];

        for (; m_Index < entries.Size(); ++m_Index) {
            if (entries[m_Index].source != OBJ_NULL)
                return;
        }
        m_Index = 0;
        if (++m_Partition > kLinkArrayPartitions - 1)
            return;
    }
}

// Dromed.exe 0x004E6EB0
void LinkArray::Iterator::Next()
{
    if (!Done()) {
        ++m_Index;
        Skip();
    }
}

// Dromed.exe 0x004E6ED0
LinkID LinkArray::Iterator::ID() const
{
    return LINKID_MAKE(m_Array.m_Relation, m_Partition, m_Index);
}

// Dromed.exe 0x004E6EF0
void LinkArray::Iterator::Link(sLink *link) const
{
    const sEntry &entry = m_Array.Entry(ID());

    link->source = entry.source;
    link->dest = entry.dest;
    link->flavor = m_Array.m_Relation;
}

// The links of an array that match a pattern.
class cLinkArrayQuery : public cBaseLinkQuery {
public:
    cLinkArrayQuery(LinkArray &array, ObjID source, ObjID dest, RelationID flavor, int lock);
    // Dromed.exe 0x004E7350
    virtual ~cLinkArrayQuery() { SafeRelease(m_pRelation); }

    // Dromed.exe 0x004E7180
    virtual int Done() { return m_Iter.Done(); }
    // Dromed.exe 0x004E7190
    virtual HRESULT Link(sLink *link)
    {
        if (m_Iter.Done())
            return E_FAIL;
        m_Iter.Link(link);
        return S_OK;
    }
    // Dromed.exe 0x004E7340
    virtual LinkID ID() { return m_Iter.ID(); }
    virtual HRESULT Next();

private:
    int Eligible();

    ObjID m_Source;          // +0x10
    ObjID m_Dest;            // +0x14
    RelationID m_Flavor;     // +0x18
    LinkArray &m_Array;      // +0x1A
    LinkArray::Iterator m_Iter; // +0x1E
    IRelation *m_pRelation;  // +0x2A
};

// Part of Dromed.exe 0x004E6F80
cLinkArrayQuery::cLinkArrayQuery(LinkArray &array, ObjID source, ObjID dest, RelationID flavor, int lock)
    : cBaseLinkQuery(lock), m_Source(source), m_Dest(dest), m_Flavor(flavor), m_Array(array), m_Iter(array),
      m_pRelation(g_pLinkMan->GetRelation(array.GetRelation()))
{
    while (!m_Iter.Done() && !Eligible())
        m_Iter.Next();
}

int cLinkArrayQuery::Eligible()
{
    LinkID id = m_Iter.ID();
    const LinkArray::sEntry &entry = m_Array.Entry(id);

    if (entry.source != m_Source && entry.source != OBJ_NULL && m_Source != LINKOBJ_WILDCARD)
        return FALSE;
    if (entry.dest != m_Dest && entry.dest != OBJ_NULL && m_Dest != LINKOBJ_WILDCARD)
        return FALSE;
    return g_pLinkMan->LinkValid(id, m_Lock);
}

// Dromed.exe 0x004E71C0
HRESULT cLinkArrayQuery::Next()
{
    m_Iter.Next();
    while (!m_Iter.Done()) {
        if (Eligible())
            return S_OK;
        m_Iter.Next();
    }
    return S_OK;
}

class cLinkArrayDelegate;

// The link store of the delegate's array (references count on the
// delegate).
class cLinkArrayLinkStore : public cBaseLinkStore {
public:
    cLinkArrayLinkStore(cLinkArrayDelegate *outer, LinkArray *array) : m_pOuter(outer), m_pArray(array) {}
    virtual ~cLinkArrayLinkStore() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef();
    virtual ULONG Release();

    virtual HRESULT AddRelation(RelationID id);
    virtual HRESULT RemoveRelation(RelationID id);
    virtual LinkID Add(const sLink *link);
    virtual HRESULT AddAtID(LinkID id, const sLink *link);
    virtual HRESULT Remove(LinkID id);
    virtual int Get(LinkID id, sLink *out);
    virtual ILinkQuery *GetAll(RelationID id);
    virtual HRESULT Reset(RelationID id);

private:
    void CheckRelation(RelationID id, int line)
    {
        if (id != m_pArray->GetRelation())
            CriticalMsg("Relation mismatch", "r:\\prj\\campatch\\skup\\campatch\\src\\linkarry.cpp", line);
    }

    cLinkArrayDelegate *m_pOuter; // +0x0C
    LinkArray *m_pArray;          // +0x08
};

// The query database of the delegate's array: it answers every query
// case by walking the array.
class cLinkArrayQueryDatabase : public ILinkQueryDatabase {
public:
    cLinkArrayQueryDatabase(cLinkArrayDelegate *outer, LinkArray *array) : m_pOuter(outer), m_pArray(array) {}
    virtual ~cLinkArrayQueryDatabase() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef();
    virtual ULONG Release();

    // Dromed.exe 0x004E7910
    virtual HRESULT AddRelation(RelationID id) { return m_pArray->GetRelation() == id ? S_OK : E_FAIL; }
    // Folded "return 0" slots in 1.37 (the array is the store's).
    virtual HRESULT RemoveRelation(RelationID) { return S_OK; }
    virtual HRESULT Add(LinkID, const sLink *) { return S_OK; }
    virtual HRESULT Remove(LinkID, const sLink *) { return S_OK; }
    virtual HRESULT Reset(RelationID) { return S_OK; }
    // Dromed.exe 0x004E7930
    virtual ILinkQuery *Query(ObjID source, ObjID dest, RelationID flavor)
    {
        return QueryComplex(source, dest, flavor, -1);
    }
    virtual ILinkQuery *QueryComplex(ObjID source, ObjID dest, RelationID flavor, int lock);

private:
    cLinkArrayDelegate *m_pOuter; // +0x08
    LinkArray *m_pArray;          // +0x04
};

class cLinkArrayDelegate : public IUnknown {
public:
    cLinkArrayDelegate() : m_nRefs(1), m_pQDB(NULL), m_pStore(NULL) {}
    // Dromed.exe 0x004F01D0
    virtual ~cLinkArrayDelegate()
    {
        delete m_pQDB;
        delete m_pStore;
    }

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    // Dromed.exe 0x004E77F0
    virtual ULONG Release()
    {
        if (--m_nRefs != 0)
            return m_nRefs;
        delete this;
        return 0;
    }

private:
    ulong m_nRefs;                     // +0x04
    LinkArray m_Array;                 // +0x08
    cLinkArrayQueryDatabase *m_pQDB;   // +0x2E
    cLinkArrayLinkStore *m_pStore;     // +0x32
};

// Dromed.exe 0x004E7820: the store and the database are made on first
// use.
HRESULT cLinkArrayDelegate::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_ILinkQueryDatabase)) {
        if (m_pQDB == NULL)
            m_pQDB = new cLinkArrayQueryDatabase(this, &m_Array);
        m_pQDB->AddRef();
        *ppObject = m_pQDB;
        return S_OK;
    }
    if (IsEqualGUID(id, &IID_ILinkStore)) {
        if (m_pStore == NULL)
            m_pStore = new cLinkArrayLinkStore(this, &m_Array);
        m_pStore->AddRef();
        *ppObject = m_pStore;
        return S_OK;
    }
    if (IsEqualGUID(id, &IID_IUnknown)) {
        AddRef();
        *ppObject = this;
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

IUnknown *CreateLinkArrayDelegate()
{
    return new cLinkArrayDelegate;
}

// Dromed.exe 0x004E7390
HRESULT cLinkArrayLinkStore::QueryInterface(REFIID id, void **ppObject)
{
    return m_pOuter->QueryInterface(id, ppObject);
}

// Dromed.exe 0x004E73B0
ULONG cLinkArrayLinkStore::AddRef()
{
    return m_pOuter->AddRef();
}

// Dromed.exe 0x004E73C0
ULONG cLinkArrayLinkStore::Release()
{
    return m_pOuter->Release();
}

// Dromed.exe 0x004E73D0
HRESULT cLinkArrayLinkStore::AddRelation(RelationID id)
{
    return m_pArray->SetRelation(id) ? S_OK : E_FAIL;
}

// Dromed.exe 0x004E7400: as in 1.37 SetRelation refuses the change, so
// the array keeps its relation.
HRESULT cLinkArrayLinkStore::RemoveRelation(RelationID id)
{
    if (id == m_pArray->GetRelation())
        m_pArray->SetRelation(RELID_NULL);
    return S_OK;
}

// Dromed.exe 0x004E7420
LinkID cLinkArrayLinkStore::Add(const sLink *link)
{
    CheckRelation(link->flavor, 0x118);
    return m_pArray->Add(link->source, link->dest);
}

// Dromed.exe 0x004E7460
HRESULT cLinkArrayLinkStore::AddAtID(LinkID id, const sLink *link)
{
    CheckRelation(link->flavor, 0x11E);
    if (link->flavor != LINKID_RELATION(id))
        CheckRelation(LINKID_RELATION(id) + 0x1000, 0x11E);
    m_pArray->AddAtID(id, link->source, link->dest);
    return S_OK;
}

// Dromed.exe 0x004E74C0
HRESULT cLinkArrayLinkStore::Remove(LinkID id)
{
    CheckRelation(LINKID_RELATION(id), 0x125);
    m_pArray->Remove(id);
    return S_OK;
}

// Dromed.exe 0x004E7510
int cLinkArrayLinkStore::Get(LinkID id, sLink *out)
{
    const LinkArray::sEntry *entry;

    CheckRelation(LINKID_RELATION(id), 0x12D);
    if (!m_pArray->InUse(id))
        return FALSE;
    if (out != NULL) {
        entry = &m_pArray->Entry(id);
        out->source = entry->source;
        out->dest = entry->dest;
        out->flavor = m_pArray->GetRelation();
    }
    return TRUE;
}

// Dromed.exe 0x004E75D0
ILinkQuery *cLinkArrayLinkStore::GetAll(RelationID id)
{
    CheckRelation(id, 0x13F);
    return new cLinkArrayQuery(*m_pArray, LINKOBJ_WILDCARD, LINKOBJ_WILDCARD, m_pArray->GetRelation(), -1);
}

// Dromed.exe 0x004E77B0
HRESULT cLinkArrayLinkStore::Reset(RelationID id)
{
    CheckRelation(id, 0x147);
    m_pArray->Clear();
    return S_OK;
}

// Dromed.exe 0x004E6F60
HRESULT cLinkArrayQueryDatabase::QueryInterface(REFIID id, void **ppObject)
{
    return m_pOuter->QueryInterface(id, ppObject);
}

// Dromed.exe 0x004EF130 (cDelegatedLinkQuery::AddRef)
ULONG cLinkArrayQueryDatabase::AddRef()
{
    return m_pOuter->AddRef();
}

// Dromed.exe 0x004EF140 (cDelegatedLinkQuery::Release)
ULONG cLinkArrayQueryDatabase::Release()
{
    return m_pOuter->Release();
}

// Dromed.exe 0x004E6F80: another relation's flavor finds nothing.
ILinkQuery *cLinkArrayQueryDatabase::QueryComplex(ObjID source, ObjID dest, RelationID flavor, int lock)
{
    RelationID own = m_pArray->GetRelation();

    if (flavor != own && flavor != RELID_WILDCARD && own != RELID_NULL)
        return CreateEmptyLinkQuery();
    return new cLinkArrayQuery(*m_pArray, source, dest, flavor, lock);
}
