// Thief PPC: src\script\lockscpt.cpp (Dromed.exe module lockscpt.obj):
// the lock script service (lockscpt.h), a static service registered with
// the script manager.
//
// 1.37's IsLocked is ObjComputeLockedState (lockprop.cpp, 0x004BE0D0):
// the object's LockCnt above 0, a count lockprop.cpp keeps of the object's
// own Locked value and the locked objects its Lock links point to
// (LockedPropListener 0x004BD6E0, PostLoadLockBuild 0x004BD450). Port:
// lockprop.cpp is not reconstructed; the stand-in is the object's own
// Locked value (ObjSelfLocked 0x004BE040: Get, so inherited), without the
// Lock links (no door of the training is locked through one) and without
// the NowLocked/NowUnlocked messages the listener sends.

#include "lockscpt.h"

#include "appagg.h"
#include "propface.h"
#include "propman.h"
#include "property.h"

// LG's interface ID (0x006833D8 in 1.37).
DEFINE_LG_GUID(IID_ILockedScriptService, 0xFB);

// ObjSelfLocked (Dromed.exe 0x004BE040) on the Locked stand-in.
static BOOL ObjSelfLocked(ObjID obj)
{
    IPropertyManager *propMan = AppGetObj(IPropertyManager);
    IProperty *prop = propMan->GetPropertyNamed("Locked");
    IBoolProperty *locked = NULL;
    int value = FALSE;

    if (prop != NULL && prop->GetID() != PROPID_NULL &&
        prop->QueryInterface(&IID_IBoolProperty, (void **)&locked) >= 0 && locked != NULL) {
        locked->Get(obj, &value);
        locked->Release();
    }
    SafeRelease(prop);
    propMan->Release();
    return value != FALSE;
}

class cLockedSrv : public cScriptServiceImplBase<ILockedScriptService, &IID_ILockedScriptService> {
public:
    // Dromed.exe 0x004BE7A0
    virtual BOOL IsLocked(const object &obj) { return ObjSelfLocked(obj); }
};

static cLockedSrv g_LockedSrvScriptService;
static sScrSrvRegData g_LockedSrvScrSrvRegData(&g_LockedSrvScriptService, &IID_ILockedScriptService);
