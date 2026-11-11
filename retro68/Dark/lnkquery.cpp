// Thief PPC: src\object\lnkquery.cpp: the bases of the link queries.

#include "lnkquery.h"

#include "linkman.h"

// The QueryInterface of the queries (folded into cNullLinkQuery's,
// Dromed.exe 0x004EF150).
HRESULT cUnknownLinkQuery::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_ILinkQuery) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x004EF050
ULONG cUnknownLinkQuery::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x004EF080
cBaseLinkQuery::cBaseLinkQuery(int lock) : m_bOwnLock(FALSE), m_Lock(lock)
{
    if (lock == -1) {
        m_Lock = g_pLinkMan->Lock();
        m_bOwnLock = TRUE;
    }
}

// Dromed.exe 0x004EF0E0
cBaseLinkQuery::~cBaseLinkQuery()
{
    if (m_bOwnLock)
        g_pLinkMan->Unlock(m_Lock);
}

// Dromed.exe 0x004EDCF0
HRESULT cBaseLinkQuery::Link(sLink *link)
{
    return g_pLinkMan->Get(ID(), link) ? S_OK : E_FAIL;
}

// Dromed.exe 0x004E7150
void *cBaseLinkQuery::Data()
{
    return g_pLinkMan->GetData(ID());
}

// Dromed.exe 0x004E7170
ILinkQuery *cBaseLinkQuery::Inverse()
{
    return CreateInverseLinkQuery(this);
}
