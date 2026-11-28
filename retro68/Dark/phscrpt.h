// Thief PPC: src\physics\phscrpt.h (Dromed.exe module phscrpt.obj): the
// physics' script message (sPhysMsg) and the physics script service
// (IPhysSrv, "Physics" in the script modules).
//
// 1.37's sPhysMsg is 0x78 bytes: the sScrMsg (0x38), Submod +0x38,
// collType +0x3C, collObj +0x40, collSubmod +0x44, collMomentum +0x48,
// collNormal +0x4C, collPt +0x58, contactType +0x64, contactObj +0x68,
// contactSubmod +0x6C, transObj +0x70, transSubmod +0x74. The message is
// named by its kind (PhysCollision, PhysContactCreate, ...). Its
// persistence (Dromed.exe 0x00527E60) writes the sScrMsg's fields and int
// version 3 only.
#ifndef PHSCRPT_H
#define PHSCRPT_H

#include "objscrt.h"
#include "phmsg.h"
#include "scrptmsg.h"
#include "scrptsrv.h"
#include "scrpttyp.h"

#define kPhysMsgVer 3

struct sPhysMsg : public sScrMsg {
    sPhysMsg();
    // FellAsleep, WokeUp, MadePhysical, MadeNonPhysical (kFellAsleepMsg ...).
    sPhysMsg(ObjID obj, int type);
    // A collision.
    sPhysMsg(ObjID obj, int submod, int type, ObjID collObject, int collSubmod, const mxs_vector &normal,
             float momentum, const mxs_vector &pt);
    // A contact made (kContactCreate) or broken.
    sPhysMsg(ObjID obj, int submod, int create, int type, ObjID contactObject, int contactSubmod);
    // An edge trigger entered (kEnter) or left.
    sPhysMsg(ObjID obj, int enterExit, ObjID transObject, int transSubmod);

    PERSIST_DECLARE_PERSISTENT();

    int Submod;
    int collType;
    ObjID collObj;
    int collSubmod;
    float collMomentum;
    mxs_vector collNormal;
    mxs_vector collPt;
    int contactType;
    ObjID contactObj;
    int contactSubmod;
    ObjID transObj;
    int transSubmod;
};

// Slot order of 1.37's cPhysSrv vtable: Init 0x0C, End 0x10, SubscribeMsg
// 0x14, UnsubscribeMsg 0x18, LaunchProjectile 0x1C, SetVelocity 0x20,
// GetVelocity 0x24, SetGravity 0x28, GetGravity 0x2C. LG's IID 0x141.
DECLARE_LG_GUID(IID_IPhysSrv);

struct IPhysSrv : public IAutoScriptService {
    virtual HRESULT SubscribeMsg(object physObj, int messageTypes) = 0;
    virtual HRESULT UnsubscribeMsg(object physObj, int messageTypes) = 0;
    virtual object LaunchProjectile(object launcher, object proj, float power, int flags, const cScrVec &addVel) = 0;
    virtual HRESULT SetVelocity(object obj, const cScrVec &vel) = 0;
    virtual HRESULT GetVelocity(object obj, cScrVec &vel) = 0;
    virtual HRESULT SetGravity(object obj, float gravity) = 0;
    virtual float GetGravity(object obj) = 0;
};

#endif
