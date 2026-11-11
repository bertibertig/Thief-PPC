// Thief PPC: src\object\linkqdb.h: a query database, an index of links
// that answers the queries of one query case.
#ifndef LINKQDB_H
#define LINKQDB_H

#include "linkbase.h"

DECLARE_LG_GUID(IID_ILinkQueryDatabase);

struct ILinkQuery;

// Vtable slots 0x0C..0x24 (cFromObjQueryDatabase, 0x00686758).
struct ILinkQueryDatabase : public IUnknown {
    virtual HRESULT AddRelation(RelationID id) = 0;
    virtual HRESULT RemoveRelation(RelationID id) = 0;
    virtual HRESULT Add(LinkID id, const sLink *link) = 0;
    virtual HRESULT Remove(LinkID id, const sLink *link) = 0;
    virtual HRESULT Reset(RelationID id) = 0;
    virtual ILinkQuery *Query(ObjID source, ObjID dest, RelationID flavor) = 0;
    // A query under lock (see ILinkManager::Lock); -1 takes its own.
    virtual ILinkQuery *QueryComplex(ObjID source, ObjID dest, RelationID flavor, int lock) = 0;
};

// The reference count and the defaults (vtable slot 0x28 is the
// destructor).
class cBaseLinkQueryDatabase : public ILinkQueryDatabase {
public:
    cBaseLinkQueryDatabase() : m_nRefs(1) {}
    virtual ~cBaseLinkQueryDatabase() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

    // Folded "return S_OK" slots in 1.37.
    virtual HRESULT AddRelation(RelationID) { return S_OK; }
    virtual HRESULT RemoveRelation(RelationID) { return S_OK; }
    // Dromed.exe 0x004E7930
    virtual ILinkQuery *Query(ObjID source, ObjID dest, RelationID flavor)
    {
        return QueryComplex(source, dest, flavor, -1);
    }

private:
    ulong m_nRefs; // +0x04
};

#endif
