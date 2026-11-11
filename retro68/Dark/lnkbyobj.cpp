// Thief PPC: src\object\lnkbyobj.cpp: the links of each object and the
// by-source and by-destination query databases.

#include "lnkbyobj.h"

#include "lnkquery.h"

LinksByObj::~LinksByObj()
{
    int handle;

    for (handle = IterFirst(); handle != -1; handle = IterNext(handle))
        delete IterValue(handle);
}

// The empty set of obj goes.
void LinksByObj::Drop(ObjID obj)
{
    cLinkSet *set;

    if (Lookup(obj, &set)) {
        delete set;
        Delete(obj);
    }
}

// Dromed.exe 0x004E8A80: in order, once.
void LinksByObj::AddLink(ObjID obj, LinkID id)
{
    cLinkSet *set;
    sLinkSetNode *node;
    int compare;

    if (!Lookup(obj, &set)) {
        set = new cLinkSet;
        Insert(obj, set);
    }
    if (set->IsEmpty()) {
        set->Append(id);
        return;
    }
    // After the last one: append.
    node = set->GetFirst();
    while (node->next != NULL)
        node = node->next;
    compare = CompareLinks(id, node->id);
    if (compare > 0 || (compare == 0 && id > node->id)) {
        set->Append(id);
        return;
    }
    for (node = set->GetFirst(); node != NULL; node = node->next) {
        if (node->id == id)
            return;
        compare = CompareLinks(id, node->id);
        if (compare < 0 || (compare == 0 && id < node->id)) {
            set->InsertBefore(node, id);
            return;
        }
    }
}

// Dromed.exe 0x004E8CB0
void LinksByObj::RemoveLink(ObjID obj, LinkID id)
{
    sLinkSetNode *node, *next;
    cLinkSet *set;

    if (!Lookup(obj, &set))
        return;
    for (node = set->GetFirst(); node != NULL; node = next) {
        next = node->next;
        if (node->id == id) {
            set->Remove(node);
            break;
        }
        if (CompareLinks(id, node->id) < 0)
            break;
    }
    if (set->IsEmpty())
        Drop(obj);
}

// Dromed.exe 0x004E8E40
void LinksByObj::RemoveRelation(RelationID flavor)
{
    sLinkSetNode *node, *next;
    cLinkSet *set;
    int handle;

    for (handle = IterFirst(); handle != -1; handle = IterNext(handle)) {
        set = IterValue(handle);
        for (node = set->GetFirst(); node != NULL; node = next) {
            next = node->next;
            if (LINKID_RELATION(node->id) == flavor)
                set->Remove(node);
        }
        if (set->IsEmpty()) {
            delete set;
            Delete(IterKey(handle));
        }
    }
}

// The links of every object that match a pattern.
class cLinksByObjQuery : public cBaseLinkQuery {
public:
    cLinksByObjQuery(LinksByObj *table, ObjID dest, RelationID flavor, int fromObj, int lock);
    virtual ~cLinksByObjQuery() { SafeRelease(m_pQuery); }

    // Dromed.exe 0x004E8F70
    virtual int Done() { return m_pQuery == NULL || m_pQuery->Done(); }
    // Dromed.exe 0x004E8F90
    virtual HRESULT Link(sLink *link) { return m_pQuery->Link(link); }
    // Dromed.exe 0x004E9430
    virtual LinkID ID() { return m_pQuery->ID(); }
    virtual HRESULT Next();

private:
    sLinkTemplate m_Pattern; // +0x10 (source: each object in turn)
    int m_Handle;            // +0x1E, the table slot
    LinksByObj *m_pTable;    // +0x26
    int m_bFromObj;          // +0x2A
    ILinkQuery *m_pQuery;    // +0x1A, the current object's
};

// Part of Dromed.exe 0x004E92B0
cLinksByObjQuery::cLinksByObjQuery(LinksByObj *table, ObjID dest, RelationID flavor, int fromObj, int lock)
    : cBaseLinkQuery(lock), m_Handle(table->IterFirst()), m_pTable(table), m_bFromObj(fromObj), m_pQuery(NULL)
{
    m_Pattern.source = LINKOBJ_WILDCARD;
    m_Pattern.dest = dest;
    m_Pattern.flavor = flavor;
    Next();
}

// Dromed.exe 0x004E8FB0. As in 1.37, the walk starts after the first
// full slot, and the query is done when the first object with matching
// links has none left (only the queries over every relation of
// ILinkManager::Query come here without a known object).
HRESULT cLinksByObjQuery::Next()
{
    sLinkTemplate pattern;

    if (m_pQuery != NULL && !m_pQuery->Done()) {
        m_pQuery->Next();
        return S_OK;
    }
    if (m_Handle == -1)
        return E_FAIL;
    m_Handle = m_pTable->IterNext(m_Handle);
    while (m_Handle != -1) {
        SafeRelease(m_pQuery);
        pattern = m_Pattern;
        pattern.source = m_pTable->IterKey(m_Handle);
        m_pQuery = m_pTable->IterValue(m_Handle)->PatternQuery(&pattern, m_Lock);
        if (!m_pQuery->Done())
            return S_OK;
        m_Handle = m_pTable->IterNext(m_Handle);
    }
    return S_OK;
}

// Dromed.exe 0x004E90F0
cFromObjQueryDatabase::cFromObjQueryDatabase(LinksByObj *table, int owns)
    : m_pTable(table != NULL ? table : new LinksByObj), m_bOwns(table == NULL || owns)
{
}

// Dromed.exe 0x004E9220
cFromObjQueryDatabase::~cFromObjQueryDatabase()
{
    if (m_bOwns)
        delete m_pTable;
}

// Dromed.exe 0x004E92B0
ILinkQuery *cFromObjQueryDatabase::QueryComplex(ObjID source, ObjID dest, RelationID flavor, int lock)
{
    sLinkTemplate pattern;
    cLinkSet *set;

    if (source != LINKOBJ_WILDCARD) {
        if (!m_pTable->Lookup(source, &set))
            return CreateEmptyLinkQuery();
        pattern.source = source;
        pattern.dest = dest;
        pattern.flavor = flavor;
        return set->PatternQuery(&pattern, lock);
    }
    return new cLinksByObjQuery(m_pTable, dest, flavor, TRUE, lock);
}

// Dromed.exe 0x004E9480
cToObjQueryDatabase::cToObjQueryDatabase(LinksByObj *table, int owns)
    : m_pTable(table != NULL ? table : new LinksByObj), m_bOwns(table == NULL || owns)
{
}

// Dromed.exe 0x004E95A0
cToObjQueryDatabase::~cToObjQueryDatabase()
{
    if (m_bOwns)
        delete m_pTable;
}

// Dromed.exe 0x004E9690: the table holds the inverse links, so the query
// runs over the inverse relation and is turned around.
ILinkQuery *cToObjQueryDatabase::QueryComplex(ObjID source, ObjID dest, RelationID flavor, int lock)
{
    ILinkQuery *query, *inverse;
    sLinkTemplate pattern;
    cLinkSet *set;

    if (dest == LINKOBJ_WILDCARD)
        query = new cLinksByObjQuery(m_pTable, source, -flavor, FALSE, lock);
    else {
        if (!m_pTable->Lookup(dest, &set))
            return CreateEmptyLinkQuery();
        pattern.source = dest;
        pattern.dest = source;
        pattern.flavor = -flavor;
        query = set->PatternQuery(&pattern, lock);
    }
    inverse = query->Inverse();
    SafeRelease(query);
    return inverse;
}
