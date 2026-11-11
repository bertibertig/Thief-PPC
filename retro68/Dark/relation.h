// Thief PPC: src\object\relation.h and relbase.h: a relation (one flavor of
// link), and the standard implementation every relation of the port uses:
// links in a link store, data in a data store, and one query database
// per query case.
#ifndef RELATION_H
#define RELATION_H

#include "linkbase.h"
#include "dynarray.h"

DECLARE_LG_GUID(IID_IRelation);

struct ILinkQuery;
struct ILinkStore;
struct IObjectSystem;

// Vtable slots 0x0C..0x48 (cStandardRelation, 0x00686E70).
struct IRelation : public IUnknown {
    virtual const sRelationDesc *Describe() = 0;
    virtual RelationID GetID() = 0;
    virtual HRESULT SetID(RelationID id) = 0;
    virtual const sRelationDataDesc *DescribeData() = 0;
    virtual IRelation *Inverse() = 0;
    virtual LinkID Add(ObjID source, ObjID dest) = 0;
    virtual LinkID AddFull(ObjID source, ObjID dest, void *data) = 0;
    virtual HRESULT Remove(LinkID id) = 0;
    virtual int Get(LinkID id, sLink *out) = 0;
    virtual HRESULT SetData(LinkID id, void *data) = 0;
    virtual void *GetData(LinkID id) = 0;
    virtual ILinkQuery *Query(ObjID source, ObjID dest) = 0;
    virtual HRESULT Notify(eRelationNotifyMsg msg, RelationNotifyData data) = 0;
    virtual HRESULT Listen(ulong interests, RelationListenFunc func, void *data) = 0;
    virtual LinkID GetSingleLink(ObjID source, ObjID dest) = 0;
    virtual int AnyLinks(ObjID source, ObjID dest) = 0;
};

// A reference-counted relation; the virtual destructor is slot 0x4C.
class cUnknownRelation : public IRelation {
public:
    cUnknownRelation() : m_nRefs(1) {}
    virtual ~cUnknownRelation() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

private:
    ulong m_nRefs; // +0x04
};

// The descriptors, the ID the link manager gave, and the listeners.
class cBaseRelation : public cUnknownRelation {
public:
    cBaseRelation(const sRelationDesc &desc, const sRelationDataDesc &ddesc);

    virtual const sRelationDesc *Describe() { return &m_Desc; }
    virtual RelationID GetID() { return m_ID; }
    virtual const sRelationDataDesc *DescribeData() { return &m_DataDesc; }
    virtual IRelation *Inverse();
    virtual HRESULT Listen(ulong interests, RelationListenFunc func, void *data);
    virtual LinkID GetSingleLink(ObjID source, ObjID dest);
    virtual int AnyLinks(ObjID source, ObjID dest);

    // link NULL: Get it from the relation.
    void CallListeners(ulong msg, LinkID id, const sLink *link);

    static IObjectSystem *gmObjSys;

protected:
    struct sListener {
        ulong interests;
        RelationListenFunc func;
        void *data;
    };

    sRelationDesc m_Desc;          // +0x08
    sRelationDataDesc m_DataDesc;  // +0x34
    RelationID m_ID;               // +0x60
    cDynArray<sListener> m_Listeners; // +0x62
};

// The four query databases, by eRelationQueryCase; each holds a
// reference.
class cLinkQueryDatabaseSet {
public:
    // Missing cases fall back: source and dest known to none known, both
    // known to source known.
    cLinkQueryDatabaseSet(ILinkQueryDatabase *none, ILinkQueryDatabase *source = NULL,
                          ILinkQueryDatabase *dest = NULL, ILinkQueryDatabase *both = NULL);
    cLinkQueryDatabaseSet(const cLinkQueryDatabaseSet &other);
    ~cLinkQueryDatabaseSet();

    ILinkQueryDatabase *DBs[kRelationNumQueryCases];

private:
    void Init();
    cLinkQueryDatabaseSet &operator=(const cLinkQueryDatabaseSet &);
};

class cStandardRelation : public cBaseRelation {
public:
    // datastore NULL: a managed store for ddesc.size bytes.
    cStandardRelation(const sRelationDesc &desc, const sRelationDataDesc &ddesc, IUnknown *store,
                      const cLinkQueryDatabaseSet &DBs, ILinkDataStore *datastore);
    virtual ~cStandardRelation();

    virtual HRESULT SetID(RelationID id);
    virtual LinkID Add(ObjID source, ObjID dest);
    virtual LinkID AddFull(ObjID source, ObjID dest, void *data);
    virtual HRESULT Remove(LinkID id);
    virtual int Get(LinkID id, sLink *out);
    virtual HRESULT SetData(LinkID id, void *data);
    virtual void *GetData(LinkID id);
    virtual ILinkQuery *Query(ObjID source, ObjID dest);
    virtual HRESULT Notify(eRelationNotifyMsg msg, RelationNotifyData data);

private:
    void Init();

    cLinkQueryDatabaseSet m_DBs;   // +0x6A
    ILinkStore *m_pStore;          // +0x7A
    ILinkDataStore *m_pDataStore;  // +0x7E
};

// A relation over a link array (all query cases in qcases get the shared
// by-object databases, or private ones for the bits of
// PrivateQDatabase(qcases)).
IRelation *CreateStandardRelation(const sRelationDesc *desc, const sRelationDataDesc *ddesc, ulong qcases);
// The same over store (NULL: a link array).
IRelation *CreateRelationFromLinkStore(const sRelationDesc *desc, const sRelationDataDesc *ddesc, IUnknown *store,
                                       ulong qcases);
IRelation *CreateCustomRelation(const sRelationDesc *desc, const sRelationDataDesc *ddesc,
                                const sCustomRelationDesc *custom);

#endif
