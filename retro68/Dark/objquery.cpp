// Thief PPC: src\object\objquery.cpp.

#include "objquery.h"

DEFINE_LG_GUID(IID_IObjectQuery, 0x301);

int cBaseObjectQuery::num_outstanding;

// Dromed.exe 0x004F89A0
HRESULT cBaseObjectQuery::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IObjectQuery) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x004F8A00
ULONG cBaseObjectQuery::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

class cNullObjectQuery : public cBaseObjectQuery {
public:
    virtual int Done() { return TRUE; }
    virtual ObjID Object() { return OBJ_NULL; }
    virtual HRESULT Next();
};

// Dromed.exe 0x004F8A70
HRESULT cNullObjectQuery::Next()
{
    return E_FAIL;
}

// Dromed.exe 0x004F8A30
IObjectQuery *CreateEmptyObjectQuery()
{
    return new cNullObjectQuery;
}

// Done once Next has cleared the object.
class cSingleObjectQuery : public cBaseObjectQuery {
public:
    cSingleObjectQuery(ObjID obj) : m_Obj(obj) {}

    virtual int Done() { return m_Obj == OBJ_NULL; }
    virtual ObjID Object();
    virtual HRESULT Next();

private:
    ObjID m_Obj; // +0x08
};

// Dromed.exe 0x004F8AC0
ObjID cSingleObjectQuery::Object()
{
    return m_Obj;
}

// Dromed.exe 0x004F8AD0
HRESULT cSingleObjectQuery::Next()
{
    m_Obj = OBJ_NULL;
    return S_OK;
}

// Dromed.exe 0x004F8A80
IObjectQuery *CreateSingleObjectQuery(ObjID obj)
{
    return new cSingleObjectQuery(obj);
}
