// Thief PPC: src\sim\objloop.cpp (part): the object system's loop
// client. Database messages go to IObjectSystem::DatabaseNotify, which
// hands them to the property and link managers.
//
// Not reconstructed yet: the application init message (the property
// interfaces and the object property modules: scale, model name and
// number, collision, particles, lights, objpos, EOS), the object
// references of the reset and post load (ObjDeleteAllRefs,
// ObjBuildAllRefs, with the physics and renderer refs), the physics
// ref resize on a map load, and the frame messages.

#include "objloop.h"

#include "appagg.h"
#include "dbasemsg.h"
#include "iobjsys.h"
#include "loopapi.h"
#include "loopids.h"
#include "loopmsg.h"

DEFINE_LG_GUID(LOOPID_ObjSys, 0x320);

// Dromed.exe 0x00425890
static void ObjSysDatabaseMsg(const sDatabaseMsg *msg)
{
    IObjectSystem *objSys = AppGetObj(IObjectSystem);

    objSys->DatabaseNotify(msg->msg | kObjNotifyDatabase, msg->file);
    objSys->Release();
}

// Dromed.exe 0x00425720
static eLoopMessageResult ObjSysReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    switch (message) {
    case kMsgEnd:
        delete (tLoopClientData *)context;
        break;
    case kMsgDatabase:
        ObjSysDatabaseMsg((const sDatabaseMsg *)data);
        break;
    }
    return kLoopDispatchContinue;
}

static ILoopClient *ObjSysClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(ObjSysReceiveMessage, context, desc);
}

// Dromed.exe 0x006A8F08
const sLoopClientDesc ObjSysLoopClientDesc = {
    &LOOPID_ObjSys,
    "Object system client",
    0x4000,
    kMsgEnd | kMsgsFrame | kMsgsMode | kMsgDatabase | kMsgAppInit | kMsgAppTerm,
    kLCF_Callback,
    { ObjSysClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainBefore, &LOOPID_SimLoop }, kMsgsFrame },
        { { kConstrainAfter, &LOOPID_Physics }, kMsgsFrame },
        { { kConstrainAfter, &LOOPID_WR }, kMsgDatabase },
    }
};
