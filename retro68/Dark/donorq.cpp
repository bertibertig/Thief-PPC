// Thief PPC: src\object\donorq.cpp.

#include "donorq.h"

// The link query inside a cPriLinkDonorQuery: the query functions go to
// the inner link query, the reference count to the donor query.
class cDelegatedLinkQuery : public ILinkQuery {
public:
    cDelegatedLinkQuery(IUnknown *outer, ILinkQuery *inner) : m_pInner(inner), m_pOuter(outer) { inner->AddRef(); }
    // Dromed.exe 0x004F77D0
    virtual ~cDelegatedLinkQuery() { SafeRelease(m_pInner); }

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    // Dromed.exe 0x004F7770
    virtual int Done() { return m_pInner->Done(); }
    // Dromed.exe 0x004F7790
    virtual HRESULT Link(sLink *link) { return m_pInner->Link(link); }
    // Dromed.exe 0x004F77B0
    virtual LinkID ID() { return m_pInner->ID(); }
    virtual void *Data() { return m_pInner->Data(); }
    // Dromed.exe 0x004F7780
    virtual HRESULT Next() { return m_pInner->Next(); }
    // Dromed.exe 0x004F77C0
    virtual ILinkQuery *Inverse() { return m_pInner->Inverse(); }

private:
    ILinkQuery *m_pInner; // +0x04
    IUnknown *m_pOuter;   // +0x08
};

// Dromed.exe 0x004F7670
HRESULT cBaseDonorQuery::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IDonorQuery) || IsEqualGUID(id, &IID_IObjectQuery) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

ULONG cBaseDonorQuery::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x004F76F0
cPriLinkDonorQuery::cPriLinkDonorQuery(ILinkQuery *links) : m_pLinks(new cDelegatedLinkQuery(this, links)) {}

// Dromed.exe 0x004F7830
cPriLinkDonorQuery::~cPriLinkDonorQuery()
{
    delete m_pLinks;
}

// Dromed.exe 0x004F7850
HRESULT cPriLinkDonorQuery::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_ILinkQuery)) {
        *ppObject = m_pLinks;
        m_pLinks->AddRef();
        return S_OK;
    }
    return cBaseDonorQuery::QueryInterface(id, ppObject);
}

// Dromed.exe 0x004F78A0
int cPriLinkDonorQuery::Done()
{
    return m_pLinks->Done();
}

// Dromed.exe 0x004F78B0
HRESULT cPriLinkDonorQuery::Next()
{
    return m_pLinks->Next();
}

// Dromed.exe 0x004F78C0
ObjID cPriLinkDonorQuery::Object()
{
    sLink link = { OBJ_NULL, OBJ_NULL, 0 };

    m_pLinks->Link(&link);
    return link.dest;
}

// Dromed.exe 0x004F78F0
tDonorPriority cPriLinkDonorQuery::Priority()
{
    return *(tDonorPriority *)m_pLinks->Data();
}
