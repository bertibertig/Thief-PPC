// Thief PPC: src\object\donorq.h and donorq_.h: the donor queries of the
// trait manager: one donor, or the destinations of a MetaProp link query
// with their priorities.
#ifndef DONORQ_H
#define DONORQ_H

#include "lnkquery.h"
#include "traitman.h"

// Answers IID_IDonorQuery and IID_IObjectQuery.
class cBaseDonorQuery : public IDonorQuery {
public:
    cBaseDonorQuery() : m_nRefs(1) {}
    virtual ~cBaseDonorQuery() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

private:
    ulong m_nRefs; // +0x04
};

// traitq.cpp
class cSingleDonorQuery : public cBaseDonorQuery {
public:
    cSingleDonorQuery(ObjID obj, tDonorPriority priority = 0) : m_Obj(obj), m_Priority(priority) {}

    // Dromed.exe 0x004FA0B0
    virtual int Done() { return m_Obj == OBJ_NULL; }
    virtual ObjID Object() { return m_Obj; }
    virtual HRESULT Next()
    {
        m_Obj = OBJ_NULL;
        return S_OK;
    }
    // Dromed.exe 0x004FA0D0
    virtual tDonorPriority Priority() { return m_Priority; }

private:
    ObjID m_Obj;                // +0x08
    tDonorPriority m_Priority;  // +0x0C
};

class cDelegatedLinkQuery;

// The links' destinations; the priority is the link data. QueryInterface
// for IID_ILinkQuery gives the link query itself.
class cPriLinkDonorQuery : public cBaseDonorQuery {
public:
    cPriLinkDonorQuery(ILinkQuery *links);
    virtual ~cPriLinkDonorQuery();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual int Done();
    virtual ObjID Object();
    virtual HRESULT Next();
    virtual tDonorPriority Priority();

private:
    cDelegatedLinkQuery *m_pLinks; // +0x08
};

#endif
