// Thief PPC: src\object\objquery.h: a query over a set of objects, and the
// simple queries of objquery.cpp.
#ifndef OBJQUERY_H
#define OBJQUERY_H

#include "comtools.h"
#include "objtype.h"

DECLARE_LG_GUID(IID_IObjectQuery);

// Vtable slots 0x0C..0x14.
struct IObjectQuery : public IUnknown {
    virtual int Done() = 0;
    virtual ObjID Object() = 0;
    virtual HRESULT Next() = 0;
};

// The base of the engine's object queries (8 bytes in the original): the
// reference count, and a count of the live queries.
class cBaseObjectQuery : public IObjectQuery {
public:
    cBaseObjectQuery() : m_nRefs(1) { ++num_outstanding; }
    virtual ~cBaseObjectQuery() { --num_outstanding; } // slot 0x18

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

    static int num_outstanding;

private:
    ulong m_nRefs;
};

// A query that is done from the start.
IObjectQuery *CreateEmptyObjectQuery();
// A query over one object.
IObjectQuery *CreateSingleObjectQuery(ObjID obj);

#endif
