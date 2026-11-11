// Thief PPC: x:\prj\tech\libsrc\darkloop\loopfact.h: the loop manager's
// client factory: the descriptions added to it, by client ID, and inner
// factories that are asked for IDs it does not know.
#ifndef LOOPFACT_H
#define LOOPFACT_H

#include "loopapi.h"
#include "dynarray.h"
#include "hashset.h"
#include "interset.h"

class cLoopClientDescTable : public cHashSet<const sLoopClientDesc *, const GUID *, cGUIDHashFunctions> {
protected:
    virtual tHashSetKey GetKey(tHashSetNode node) const
    {
        return (tHashSetKey)((const sLoopClientDesc *)node)->pID;
    }
};

class cLoopClientFactory : public ILoopClientFactory {
public:
    cLoopClientFactory();
    virtual ~cLoopClientFactory();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

    virtual short GetVersion() { return 1; }
    virtual tLoopClientID **QuerySupport();
    virtual int DoesSupport(tLoopClientID *id);
    virtual HRESULT GetClient(tLoopClientID *id, tLoopClientData data, ILoopClient **ppClient);

    HRESULT AddInnerFactory(ILoopClientFactory *factory);
    HRESULT RemoveInnerFactory(ILoopClientFactory *factory);
    void ReleaseAll();
    HRESULT AddClient(const sLoopClientDesc *desc);
    HRESULT AddClients(const sLoopClientDesc **descs);
    HRESULT RemoveClient(tLoopClientID *id);

private:
    ulong m_nRefs;
    cLoopClientDescTable m_Descs;
    cDynArray<ILoopClientFactory *> m_InnerFactories;
};

#endif
