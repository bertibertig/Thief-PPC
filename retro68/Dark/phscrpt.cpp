// Thief PPC: src\physics\phscrpt.cpp (Dromed.exe module phscrpt.obj): the
// physics' script message (sPhysMsg: its names, factory and persistence)
// and the physics script service (phscrpt.h), a static service registered
// with the script manager.

#include "phscrpt.h"

#include "phmod.h"
#include "physapi.h"
#include "thief_platform.h"

// LG's interface ID.
DEFINE_LG_GUID(IID_IPhysSrv, 0x141);

// The constructors' message names (sPhysMsg(ObjID, ePhysScriptMsgType)
// and the others, inlined into phmsg.cpp's senders).
static const char *TypeName(int type)
{
    switch (type) {
    case kFellAsleepMsg:
        return "PhysFellAsleep";
    case kWokeUpMsg:
        return "PhysWokeUp";
    case kMadePhysMsg:
        return "PhysMadePhysical";
    case kMadeNonPhysMsg:
        return "PhysMadeNonPhysical";
    default:
        return "PhysUnknown";
    }
}

static void ClearFields(sPhysMsg *msg)
{
    mxs_vector zero = { 0, 0, 0 };

    msg->Submod = -1;
    msg->collType = kCollNone;
    msg->collObj = OBJ_NULL;
    msg->collSubmod = -1;
    msg->collMomentum = 0;
    msg->collNormal = zero;
    msg->collPt = zero;
    msg->contactType = kContactNone;
    msg->contactObj = OBJ_NULL;
    msg->contactSubmod = -1;
    msg->transObj = OBJ_NULL;
    msg->transSubmod = -1;
}

sPhysMsg::sPhysMsg()
{
    ClearFields(this);
}

sPhysMsg::sPhysMsg(ObjID obj, int type) : sScrMsg(obj, TypeName(type))
{
    ClearFields(this);
}

sPhysMsg::sPhysMsg(ObjID obj, int submod, int type, ObjID collObject, int collSub, const mxs_vector &normal,
                   float momentum, const mxs_vector &pt)
    : sScrMsg(obj, "PhysCollision")
{
    ClearFields(this);
    Submod = submod;
    collType = type;
    collObj = collObject;
    collSubmod = collSub;
    collMomentum = momentum;
    collNormal = normal;
    collPt = pt;
}

sPhysMsg::sPhysMsg(ObjID obj, int submod, int create, int type, ObjID contactObject, int contactSub)
    : sScrMsg(obj, create == kContactCreate ? "PhysContactCreate" : "PhysContactDestroy")
{
    ClearFields(this);
    Submod = submod;
    contactType = type;
    contactObj = contactObject;
    contactSubmod = contactSub;
}

sPhysMsg::sPhysMsg(ObjID obj, int enterExit, ObjID transObject, int transSub)
    : sScrMsg(obj, enterExit == kEnter ? "PhysEnter" : "PhysExit")
{
    ClearFields(this);
    transObj = transObject;
    transSubmod = transSub;
}

// Dromed.exe 0x00527DB0
static sPersistent *g_PersistFactorysPhysMsg()
{
    return new sPhysMsg;
}

static sPersistReg g_PersistRegsPhysMsg(g_PersistFactorysPhysMsg, "sPhysMsg");

// Dromed.exe 0x00527E50
const char *sPhysMsg::GetName()
{
    return "sPhysMsg";
}

// Dromed.exe 0x00527E60: the version only, none of the fields.
BOOL sPhysMsg::Persistence()
{
    if (!sScrMsg::Persistence() || PersistentVersion(kPhysMsgVer) != kPhysMsgVer)
        return FALSE;
    return TRUE;
}

class cPhysSrv : public cScriptServiceImplBase<IPhysSrv, &IID_IPhysSrv> {
public:
    // Dromed.exe 0x00527BE0: S_FALSE.
    virtual HRESULT SubscribeMsg(object physObj, int messageTypes)
    {
        PhysSubscribe(physObj, messageTypes);
        return S_FALSE;
    }

    // Dromed.exe 0x00527C20: S_FALSE.
    virtual HRESULT UnsubscribeMsg(object physObj, int messageTypes)
    {
        PhysUnsubscribe(physObj, messageTypes);
        return S_FALSE;
    }

    // Dromed.exe 0x00527C60: launchProjectile (gunproj.cpp, 0x004BF1D0)
    // creates the projectile from its archetype; the weapons are step 5
    // (the physics' part, PhysLaunchObject, is in physapi.cpp).
    virtual object LaunchProjectile(object launcher, object proj, float power, int flags, const cScrVec &addVel)
    {
        (void)launcher;
        (void)proj;
        (void)power;
        (void)flags;
        (void)addVel;
        SCRSRV_NOT_PORTED("Physics.LaunchProjectile");
        return object(OBJ_NULL);
    }

    // Dromed.exe 0x00527C90
    virtual HRESULT SetVelocity(object obj, const cScrVec &vel)
    {
        PhysSetVelocity(obj, &vel);
        return S_OK;
    }

    // Dromed.exe 0x00527CB0
    virtual HRESULT GetVelocity(object obj, cScrVec &vel)
    {
        PhysGetVelocity(obj, &vel);
        return S_OK;
    }

    // Dromed.exe 0x00527CD0
    virtual HRESULT SetGravity(object obj, float gravity)
    {
        PhysSetGravity(obj, gravity);
        return S_OK;
    }

    // Dromed.exe 0x00527CF0
    virtual float GetGravity(object obj) { return PhysGetGravity(obj); }
};

static cPhysSrv g_PhysSrvScriptService;
static sScrSrvRegData g_PhysSrvScrSrvRegData(&g_PhysSrvScriptService, &IID_IPhysSrv);
