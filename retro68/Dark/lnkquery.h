// Thief PPC: src\object\lnkquery.h and lnkquer_.h: a query over links,
// and the bases of the engine's queries.
#ifndef LNKQUERY_H
#define LNKQUERY_H

#include "linkbase.h"

DECLARE_LG_GUID(IID_ILinkQuery);

// Vtable slots 0x0C..0x20 (cLinkArrayQuery, 0x00686668).
struct ILinkQuery : public IUnknown {
    virtual int Done() = 0;
    virtual HRESULT Link(sLink *link) = 0;
    virtual LinkID ID() = 0;
    virtual void *Data() = 0;
    virtual HRESULT Next() = 0;
    // The same links seen from the inverse relation.
    virtual ILinkQuery *Inverse() = 0;
};

// A reference-counted query; the virtual destructor is slot 0x24.
class cUnknownLinkQuery : public ILinkQuery {
public:
    cUnknownLinkQuery() : m_nRefs(1) {}
    virtual ~cUnknownLinkQuery() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

private:
    ulong m_nRefs; // +0x04
};

// A query that holds a lock of the link manager (lock -1: take one of its
// own, released with the query), and finds Data and Inverse through it.
class cBaseLinkQuery : public cUnknownLinkQuery {
public:
    cBaseLinkQuery(int lock);
    virtual ~cBaseLinkQuery();

    virtual HRESULT Link(sLink *link);
    virtual void *Data();
    virtual ILinkQuery *Inverse();

protected:
    int m_bOwnLock; // +0x08
    int m_Lock;     // +0x0C
};

// A query that is done from the start (querynul.cpp).
ILinkQuery *CreateEmptyLinkQuery();
// query seen from the inverse relation; it holds a reference to query
// (relinver.cpp).
ILinkQuery *CreateInverseLinkQuery(ILinkQuery *query);

#endif
