// Thief PPC: x:\prj\tech\libsrc\script\scrptsrv.h: the script services,
// the engine's functions the scripts call (object, link, property, ...).
//
// A service is a static object that registers itself (sScrSrvRegData)
// in the list the manager walks in GameInit: each is exposed under its
// interface ID, then Init'ed and Released; GameEnd End's and Releases
// them. A service's interface starts with IUnknown, Init (0x0C) and End
// (0x10). Scripts get a service with IScriptMan::GetService; one that is
// not exposed is the null service (nullsrv.cpp).
#ifndef SCRPTSRV_H
#define SCRPTSRV_H

#include "comtools.h"
#include "dynarray.h"

struct IAutoScriptService : public IUnknown {
    virtual void Init() = 0;
    virtual void End() = 0;
};

struct sScrSrvRegData;

// The registrations in the order of the static constructors (in 1.37 the
// global g_ScrSrvRegData of scrptman.obj; a function's static here so it
// exists before the first registration).
cDynArray<sScrSrvRegData *> &ScrSrvRegData();

struct sScrSrvRegData {
    sScrSrvRegData(IAutoScriptService *service, const GUID *guid) : pService(service), pGuid(guid)
    {
        ScrSrvRegData().Append(this);
    }

    IAutoScriptService *pService;
    const GUID *pGuid;
};

// cScriptServiceImplBase (cCTUnaggregated with kCTU_NoSelfDelete): a
// static service, counted but never deleted; it answers its own interface
// ID and IUnknown. Init and End do nothing unless overridden.
template <class INTERFACE, const GUID *pIID>
class cScriptServiceImplBase : public INTERFACE {
public:
    cScriptServiceImplBase() : m_nRefs(1) {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject)
    {
        if (IsEqualGUID(id, pIID) || IsEqualGUID(id, &IID_IUnknown)) {
            *ppObject = this;
            AddRef();
            return S_OK;
        }
        *ppObject = NULL;
        return E_NOINTERFACE;
    }
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release() { return m_nRefs > 0 ? --m_nRefs : 0; }
    virtual void Init() {}
    virtual void End() {}

private:
    ULONG m_nRefs;
};

// Port: a service method that is not reconstructed yet (its system is
// missing) logs this once per method and returns a neutral value. No
// reconstructed script class calls one.
void ScrSrvNotPorted(const char *pszMethod, int *pLogged);
#define SCRSRV_NOT_PORTED(method)                 \
    do {                                          \
        static int s_logged;                      \
        ScrSrvNotPorted((method), &s_logged);     \
    } while (0)

#endif
