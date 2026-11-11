// Thief PPC: src\object\relinver.cpp: a relation and a query seen from the
// other end: sources and destinations swapped, the flavor negated.

#include "relation.h"

#include "lnkquery.h"

// The listener of a relation, called through the inverse with the link
// turned around. The nodes stay until the program ends, as in 1.37
// (a list at 0x007DCC68).
struct sInverseListener {
    RelationListenFunc func;
    void *data;
};

class cInverseRelation : public IRelation {
public:
    cInverseRelation(IRelation *relation);
    virtual ~cInverseRelation();

    // cCTUnaggregated<IRelation> (Dromed.exe 0x004F0950, 0x004F09B0)
    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

    // Dromed.exe 0x004F0330
    virtual const sRelationDesc *Describe() { return &m_Desc; }
    // Dromed.exe 0x004F0340
    virtual RelationID GetID() { return -m_pRelation->GetID(); }
    // Dromed.exe 0x004F0360
    virtual HRESULT SetID(RelationID id) { return m_pRelation->SetID(-id); }
    // Dromed.exe 0x004F0380
    virtual const sRelationDataDesc *DescribeData() { return m_pRelation->DescribeData(); }
    // Dromed.exe 0x004F0390
    virtual IRelation *Inverse()
    {
        m_pRelation->AddRef();
        return m_pRelation;
    }
    // Dromed.exe 0x004F03B0
    virtual LinkID Add(ObjID source, ObjID dest) { return LINKID_INVERT(m_pRelation->Add(dest, source)); }
    // Dromed.exe 0x004F03F0
    virtual LinkID AddFull(ObjID source, ObjID dest, void *data)
    {
        return LINKID_INVERT(m_pRelation->AddFull(dest, source, data));
    }
    // Dromed.exe 0x004F0440
    virtual HRESULT Remove(LinkID id) { return m_pRelation->Remove(LINKID_INVERT(id)); }
    // Dromed.exe 0x004F0480
    virtual int Get(LinkID id, sLink *out)
    {
        if (!m_pRelation->Get(LINKID_INVERT(id), out))
            return FALSE;
        InvertLink(out);
        return TRUE;
    }
    // Dromed.exe 0x004F0500
    virtual HRESULT SetData(LinkID id, void *data) { return m_pRelation->SetData(LINKID_INVERT(id), data); }
    // Dromed.exe 0x004F0550
    virtual void *GetData(LinkID id) { return m_pRelation->GetData(LINKID_INVERT(id)); }
    virtual ILinkQuery *Query(ObjID source, ObjID dest);
    // Dromed.exe 0x004F0590
    virtual HRESULT Notify(eRelationNotifyMsg msg, RelationNotifyData data) { return m_pRelation->Notify(msg, data); }
    virtual HRESULT Listen(ulong interests, RelationListenFunc func, void *data);
    // Dromed.exe 0x004F0750
    virtual LinkID GetSingleLink(ObjID source, ObjID dest) { return m_pRelation->GetSingleLink(dest, source); }
    // Dromed.exe 0x004F0770
    virtual int AnyLinks(ObjID source, ObjID dest) { return m_pRelation->AnyLinks(dest, source); }

private:
    static void Listener(sRelationListenMsg *msg, void *data);

    ulong m_nRefs;           // +0x04
    IRelation *m_pRelation;  // +0x08
    sRelationDesc m_Desc;    // +0x0C, the name with "~" in front
};

// Dromed.exe 0x004F0240
cInverseRelation::cInverseRelation(IRelation *relation) : m_nRefs(1), m_pRelation(relation)
{
    relation->AddRef();
    m_Desc = *relation->Describe();
    strcpy(m_Desc.name, "~");
    strncat(m_Desc.name, relation->Describe()->name, sizeof(m_Desc.name) - 1 - strlen(m_Desc.name));
}

// Dromed.exe 0x004F02E0
cInverseRelation::~cInverseRelation()
{
    SafeRelease(m_pRelation);
}

HRESULT cInverseRelation::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IRelation) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

ULONG cInverseRelation::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x004F05B0
void cInverseRelation::Listener(sRelationListenMsg *msg, void *data)
{
    sInverseListener *listener = (sInverseListener *)data;
    sRelationListenMsg inverse = *msg;

    inverse.id = LINKID_INVERT(msg->id);
    InvertLink(&inverse.link);
    listener->func(&inverse, listener->data);
}

// Dromed.exe 0x004F06B0
HRESULT cInverseRelation::Listen(ulong interests, RelationListenFunc func, void *data)
{
    sInverseListener *listener = new sInverseListener;

    listener->func = func;
    listener->data = data;
    return m_pRelation->Listen(interests, Listener, listener);
}

class cInverseQuery : public ILinkQuery {
public:
    cInverseQuery(ILinkQuery *query) : m_pQuery(query), m_nRefs(1) { query->AddRef(); }
    virtual ~cInverseQuery() { SafeRelease(m_pQuery); }

    virtual HRESULT QueryInterface(REFIID id, void **ppObject)
    {
        if (IsEqualGUID(id, &IID_ILinkQuery) || IsEqualGUID(id, &IID_IUnknown)) {
            *ppObject = this;
            AddRef();
            return S_OK;
        }
        *ppObject = NULL;
        return E_NOINTERFACE;
    }
    // Dromed.exe 0x004F0790
    virtual ULONG AddRef() { return ++m_nRefs; }
    // Dromed.exe 0x004F07A0
    virtual ULONG Release()
    {
        if (--m_nRefs != 0)
            return m_nRefs;
        delete this;
        return 0;
    }

    // Dromed.exe 0x004F07D0
    virtual int Done() { return m_pQuery->Done(); }
    // Dromed.exe 0x004F07E0
    virtual HRESULT Link(sLink *link)
    {
        HRESULT result = m_pQuery->Link(link);

        if (result >= 0)
            InvertLink(link);
        return result;
    }
    // Dromed.exe 0x004F08A0
    virtual LinkID ID() { return LINKID_INVERT(m_pQuery->ID()); }
    // Dromed.exe 0x004F08E0
    virtual void *Data() { return m_pQuery->Data(); }
    // Dromed.exe 0x004F0810
    virtual HRESULT Next() { return m_pQuery->Next(); }
    // Dromed.exe 0x004F08F0
    virtual ILinkQuery *Inverse()
    {
        m_pQuery->AddRef();
        return m_pQuery;
    }

private:
    ILinkQuery *m_pQuery; // +0x04
    ulong m_nRefs;        // +0x08
};

// Dromed.exe 0x004F0820
ILinkQuery *cInverseRelation::Query(ObjID source, ObjID dest)
{
    ILinkQuery *query = m_pRelation->Query(dest, source), *inverse = query->Inverse();

    SafeRelease(query);
    return inverse;
}

// Dromed.exe 0x004F0860
ILinkQuery *CreateInverseLinkQuery(ILinkQuery *query)
{
    return new cInverseQuery(query);
}

// The inverse of relation (cBaseRelation::Inverse, Dromed.exe 0x004EF2D0).
IRelation *CreateInverseRelation(IRelation *relation)
{
    return new cInverseRelation(relation);
}
