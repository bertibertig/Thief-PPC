// Thief PPC: x:\prj\tech\libsrc\darkloop\loopfact.cpp.

#include "loopfact.h"

static const char kFile[] = "x:\\prj\\tech\\libsrc\\darkloop\\loopfact.cpp";

// Dromed.exe 0x00618710
cLoopClientFactory::cLoopClientFactory() : m_nRefs(1)
{
}

// Dromed.exe 0x00618750
cLoopClientFactory::~cLoopClientFactory()
{
}

// Dromed.exe 0x00618D80 (cCTUnaggregated)
HRESULT cLoopClientFactory::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_ILoopClientFactory) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x00618DE0 (cCTUnaggregated)
ULONG cLoopClientFactory::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x006187B0: the IDs of the descriptions in table order, NULL
// terminated, in a dynamic array's storage the caller frees.
tLoopClientID **cLoopClientFactory::QuerySupport()
{
    tLoopClientID **ids = NULL;
    uint count = 0;
    tHashSetHandle handle;
    const sLoopClientDesc *desc;

    for (desc = m_Descs.GetFirst(handle); desc != NULL; desc = m_Descs.GetNext(handle)) {
        if (((count + 3) & ~3u) != ((count + 4) & ~3u))
            cDABaseSrvFns::DoResize((void **)&ids, sizeof(*ids), (count + 4) & ~3u);
        ids[count++] = desc->pID;
    }
    if (((count + 3) & ~3u) != ((count + 4) & ~3u))
        cDABaseSrvFns::DoResize((void **)&ids, sizeof(*ids), (count + 4) & ~3u);
    ids[count] = NULL;
    return ids;
}

// Dromed.exe 0x00618880
int cLoopClientFactory::DoesSupport(tLoopClientID *id)
{
    return m_Descs.Search(id) != NULL;
}

// Dromed.exe 0x006188F0: a known description makes the client by its
// factory type; an unknown ID goes to the inner factories in order until
// one returns a client.
HRESULT cLoopClientFactory::GetClient(tLoopClientID *id, tLoopClientData data, ILoopClient **ppClient)
{
    const sLoopClientDesc *desc = m_Descs.Search(id);
    uint i;

    *ppClient = NULL;
    if (desc == NULL) {
        for (i = 0; i < m_InnerFactories.Size() && *ppClient == NULL; ++i)
            m_InnerFactories[i]->GetClient(id, data, ppClient);
    } else {
        switch (desc->factoryType) {
        case kLCF_None:
            break;
        case kLCF_Singleton:
            *ppClient = desc->factory.pClient;
            (*ppClient)->AddRef();
            break;
        case kLCF_Callback:
            *ppClient = desc->factory.pfnFactory(desc, data);
            break;
        case kLCF_FactObj:
            desc->factory.pFactory->GetClient(id, data, ppClient);
            break;
        default:
            CriticalMsg("Invalid factory type", kFile, 0x6B);
            break;
        }
    }
    return *ppClient != NULL ? S_OK : E_FAIL;
}

// Dromed.exe 0x00618A10
HRESULT cLoopClientFactory::AddInnerFactory(ILoopClientFactory *factory)
{
    m_InnerFactories.Append(factory);
    factory->AddRef();
    return S_OK;
}

// Dromed.exe 0x00618A50: the last factory takes the removed one's place.
HRESULT cLoopClientFactory::RemoveInnerFactory(ILoopClientFactory *factory)
{
    uint i, last;

    for (i = 0; i < m_InnerFactories.Size(); ++i) {
        if (m_InnerFactories[i] == factory)
            break;
    }
    if (i >= m_InnerFactories.Size())
        return E_FAIL;
    factory->Release();
    last = m_InnerFactories.Size() - 1;
    if (i != last)
        m_InnerFactories[i] = m_InnerFactories[last];
    m_InnerFactories.SetSize(last);
    return S_OK;
}

// Dromed.exe 0x00618B20: releases the inner factories (they stay listed).
void cLoopClientFactory::ReleaseAll()
{
    uint i;

    for (i = 0; i < m_InnerFactories.Size(); ++i)
        m_InnerFactories[i]->Release();
}

// Dromed.exe 0x00618B70
HRESULT cLoopClientFactory::AddClient(const sLoopClientDesc *desc)
{
    if (m_Descs.Search(desc->pID) != NULL)
        CriticalMsg("Double add of loop client", kFile, 0xA0);
    m_Descs.Insert(desc);
    if (desc->factoryType == kLCF_Singleton)
        desc->factory.pClient->AddRef();
    else if (desc->factoryType == kLCF_FactObj)
        desc->factory.pFactory->AddRef();
    return S_OK;
}

// Dromed.exe 0x00618C20
HRESULT cLoopClientFactory::AddClients(const sLoopClientDesc **descs)
{
    HRESULT result = S_OK;

    for (; *descs != NULL; ++descs) {
        if (AddClient(*descs) != S_OK)
            result = E_FAIL;
    }
    return result;
}

// Dromed.exe 0x00618C60
HRESULT cLoopClientFactory::RemoveClient(tLoopClientID *id)
{
    const sLoopClientDesc *desc = m_Descs.RemoveByKey(id);

    if (desc == NULL)
        CriticalMsg("Client to remove from simple factory is not present", kFile, 199);
    else if (desc->factoryType == kLCF_Singleton)
        desc->factory.pClient->Release();
    else if (desc->factoryType == kLCF_FactObj)
        desc->factory.pFactory->Release();
    return desc != NULL ? S_OK : E_FAIL;
}

// Dromed.exe 0x00618D40
ILoopClientFactory *CreateLoopFactory(const sLoopClientDesc **descs)
{
    cLoopClientFactory *factory = new cLoopClientFactory;

    factory->AddClients(descs);
    return factory;
}
