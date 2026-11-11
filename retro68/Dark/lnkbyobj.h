// Thief PPC: src\object\lnkbyobj.h: the links of each object, sorted, and
// the query databases over them: links by source (cFromObjQueryDatabase)
// and by destination (cToObjQueryDatabase, which keeps the inverse link
// IDs).
#ifndef LNKBYOBJ_H
#define LNKBYOBJ_H

#include "hashpp.h"
#include "linkqdb.h"
#include "linkset.h"

// Object -> its link set, ordered by CompareLinks, then by ID.
class LinksByObj : public cHashTable<int, cLinkSet *, cScalarHashFunctions<int> > {
public:
    LinksByObj() {}
    virtual ~LinksByObj();

    void AddLink(ObjID obj, LinkID id);
    void RemoveLink(ObjID obj, LinkID id);
    void RemoveRelation(RelationID flavor);

protected:
    // Dromed.exe 0x004E91F0
    virtual int CompareLinks(LinkID a, LinkID b) { return (int)((ulong)a - (ulong)b); }

private:
    void Drop(ObjID obj);
};

class cFromObjQueryDatabase : public cBaseLinkQueryDatabase {
public:
    // table NULL: a table of its own.
    cFromObjQueryDatabase(LinksByObj *table, int owns = FALSE);
    virtual ~cFromObjQueryDatabase();

    // Dromed.exe 0x004E9250
    virtual HRESULT Add(LinkID id, const sLink *link)
    {
        m_pTable->AddLink(link->source, id);
        return S_OK;
    }
    // Dromed.exe 0x004E9270
    virtual HRESULT Remove(LinkID id, const sLink *link)
    {
        m_pTable->RemoveLink(link->source, id);
        return S_OK;
    }
    // Dromed.exe 0x004E9290
    virtual HRESULT Reset(RelationID id)
    {
        m_pTable->RemoveRelation(id);
        return S_OK;
    }
    virtual ILinkQuery *QueryComplex(ObjID source, ObjID dest, RelationID flavor, int lock);

private:
    LinksByObj *m_pTable; // +0x08
    int m_bOwns;          // +0x0C
};

class cToObjQueryDatabase : public cBaseLinkQueryDatabase {
public:
    cToObjQueryDatabase(LinksByObj *table, int owns = FALSE);
    virtual ~cToObjQueryDatabase();

    // Dromed.exe 0x004E95D0
    virtual HRESULT Add(LinkID id, const sLink *link)
    {
        m_pTable->AddLink(link->dest, LINKID_INVERT(id));
        return S_OK;
    }
    // Dromed.exe 0x004E9620
    virtual HRESULT Remove(LinkID id, const sLink *link)
    {
        m_pTable->RemoveLink(link->dest, LINKID_INVERT(id));
        return S_OK;
    }
    // Dromed.exe 0x004E9670
    virtual HRESULT Reset(RelationID id)
    {
        m_pTable->RemoveRelation(-id);
        return S_OK;
    }
    virtual ILinkQuery *QueryComplex(ObjID source, ObjID dest, RelationID flavor, int lock);

private:
    LinksByObj *m_pTable; // +0x08
    int m_bOwns;          // +0x0C
};

#endif
