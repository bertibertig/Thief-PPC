// Thief PPC: src\object\linkboth.cpp: the both-known query database. The
// sets are unsorted, newest link first.

#include "linkboth.h"

#include "lnkquery.h"

static sTwoObjKey TwoObjKey(ObjID source, ObjID dest)
{
    sTwoObjKey key;

    key.source = (short)source;
    key.dest = (short)dest;
    return key;
}

cBothObjTable::~cBothObjTable()
{
    int handle;

    for (handle = IterFirst(); handle != -1; handle = IterNext(handle))
        delete IterValue(handle);
}

// Dromed.exe 0x004E7950
cBothKnownQueryDatabase::cBothKnownQueryDatabase(cBothObjTable *table)
    : m_pTable(table), m_pRels(NULL), m_nRels(0), m_bOwns(FALSE)
{
    if (m_pTable == NULL) {
        m_pTable = new cBothObjTable;
        m_bOwns = TRUE;
    }
}

// Dromed.exe 0x004E7B80: a shared table loses the links of its
// relations.
cBothKnownQueryDatabase::~cBothKnownQueryDatabase()
{
    sRelNode *node;

    if (!m_bOwns) {
        for (node = m_pRels; node != NULL; node = node->next)
            Reset(node->id);
    } else
        delete m_pTable;
    while (m_pRels != NULL) {
        node = m_pRels;
        m_pRels = node->next;
        delete node;
    }
}

int cBothKnownQueryDatabase::HasRelation(RelationID id) const
{
    sRelNode *node;

    for (node = m_pRels; node != NULL; node = node->next) {
        if (node->id == id)
            return TRUE;
    }
    return FALSE;
}

// Dromed.exe 0x004E7C40
HRESULT cBothKnownQueryDatabase::AddRelation(RelationID id)
{
    sRelNode *node;

    if (HasRelation(id))
        return S_OK;
    node = new sRelNode;
    node->id = id;
    node->next = m_pRels;
    m_pRels = node;
    ++m_nRels;
    return S_OK;
}

// Dromed.exe 0x004E7CE0
HRESULT cBothKnownQueryDatabase::Add(LinkID id, const sLink *link)
{
    sTwoObjKey key = TwoObjKey(link->source, link->dest);
    sLinkSetNode *node;
    cLinkSet *set;

    if (!m_pTable->Lookup(key, &set) || set == NULL) {
        set = new cLinkSet;
        m_pTable->Set(key, set);
    }
    for (node = set->GetFirst(); node != NULL; node = node->next) {
        if (node->id == id)
            return S_OK;
    }
    set->Prepend(id);
    ++set->m_nCount;
    return S_OK;
}

// Dromed.exe 0x004E7F10: the empty set stays.
HRESULT cBothKnownQueryDatabase::Remove(LinkID id, const sLink *link)
{
    sLinkSetNode *node;
    cLinkSet *set;

    if (!m_pTable->Lookup(TwoObjKey(link->source, link->dest), &set) || set == NULL)
        return S_FALSE;
    for (node = set->GetFirst(); node != NULL; node = node->next) {
        if (node->id == id) {
            set->Remove(node);
            --set->m_nCount;
            break;
        }
    }
    return S_OK;
}

// Dromed.exe 0x004E8080: a table of one relation is cleared, in a shared
// one the relation's links go.
HRESULT cBothKnownQueryDatabase::Reset(RelationID id)
{
    sLinkSetNode *node, *next;
    cLinkSet *set;
    int handle;

    if (!m_bOwns || m_nRels > 1) {
        for (handle = m_pTable->IterFirst(); handle != -1; handle = m_pTable->IterNext(handle)) {
            set = m_pTable->IterValue(handle);
            for (node = set->GetFirst(); node != NULL; node = next) {
                next = node->next;
                if (LINKID_RELATION(node->id) == id)
                    set->Remove(node);
            }
            if (set->m_nCount == 0) {
                delete set;
                m_pTable->Delete(m_pTable->IterKey(handle));
            }
        }
        return S_OK;
    }
    if (!HasRelation(id))
        CriticalMsg("Rels.HasElem(id)", "r:\\prj\\campatch\\skup\\campatch\\src\\linkboth.cpp", 0x74);
    for (handle = m_pTable->IterFirst(); handle != -1; handle = m_pTable->IterNext(handle))
        delete m_pTable->IterValue(handle);
    m_pTable->Clear(kHashDefaultSize);
    return S_OK;
}

// Dromed.exe 0x004E82F0
ILinkQuery *cBothKnownQueryDatabase::QueryComplex(ObjID source, ObjID dest, RelationID flavor, int lock)
{
    sLinkTemplate pattern;
    cLinkSet *set;

    if (source == LINKOBJ_WILDCARD || dest == LINKOBJ_WILDCARD)
        CriticalMsg("source != LINKOBJ_WILDCARD && dest != LINKOBJ_WILDCARD",
                    "r:\\prj\\campatch\\skup\\campatch\\src\\linkboth.cpp", 0x94);
    if (!m_pTable->Lookup(TwoObjKey(source, dest), &set) || set == NULL)
        return CreateEmptyLinkQuery();
    if (!m_bOwns || (m_nRels > 1 && flavor != RELID_WILDCARD)) {
        pattern.source = source;
        pattern.dest = dest;
        pattern.flavor = flavor;
        return set->PatternQuery(&pattern, lock);
    }
    if (flavor != RELID_WILDCARD && !HasRelation(flavor))
        CriticalMsg("rel == LINKOBJ_WILDCARD || Rels.HasElem(rel)",
                    "r:\\prj\\campatch\\skup\\campatch\\src\\linkboth.cpp", 0xA1);
    return set->Query(lock);
}

// Dromed.exe 0x004E84A0
ILinkQueryDatabase *CreateBothKnownLinkQueryDatabase()
{
    return new cBothKnownQueryDatabase(NULL);
}
