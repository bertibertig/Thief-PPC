// Thief PPC: src\object\linkqdb.cpp: the base of the query databases.

#include "linkqdb.h"

// Dromed.exe 0x004EDC20
HRESULT cBaseLinkQueryDatabase::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_ILinkQueryDatabase) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x004EDC80
ULONG cBaseLinkQueryDatabase::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}
