// Thief PPC: src\physics\physloop.cpp (Dromed.exe module physloop.obj),
// the physics' loop clients: "Physics Client" in the game mode runs the
// player's motions and the physics each frame; "Physics Base Client" in
// the base mode takes the same messages (one receive function for both).
//
// Not reconstructed yet: the particles, the moving terrain, the
// application init (ParticlesInit, PhysInit, PhysRefSystemInit,
// InitPlayerMotion, the physics commands) and term, and the database
// message (0x0052F900: the models deregistered and the contact links
// cleared on a reset, the PHYS_SYSTEM block on a load). The port's
// physics (phcore.cpp) has only the player's model.

#include "loopids.h"

#include "appagg.h"
#include "dbasemsg.h"
#include "loopapi.h"
#include "loopmsg.h"
#include "objloop.h"
#include "phmod.h"
#include "PortDebug.h"
#include "simman.h"
#include "simstate.h"
#include "simtime.h"

DEFINE_LG_GUID(LOOPID_Physics, 0x328);
DEFINE_LG_GUID(LOOPID_PhysicsBase, 0x329);

// Dromed.exe 0x0055FC20: the physics' sim listener does nothing in 1.37.
static void PhysSimListener(const sDispatchMsg *, const sDispatchListenerDesc *)
{
}

// 0x006DC500: start and resume.
static const sDispatchListenerDesc kPhysSimListenerDesc = { &LOOPID_Physics, kSimInit | kSimResume, PhysSimListener,
                                                            NULL };

// Dromed.exe 0x0052F8D0
static void PhysListenToSim(void)
{
    ISimManager *simMan = AppGetObj(ISimManager);

    simMan->Listen(&kPhysSimListenerDesc);
    SafeRelease(simMan);
}

// Dromed.exe 0x0052F7C0
static eLoopMessageResult PhysReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    switch (message) {
    case kMsgNormalFrame:
        // Port: the free camera (ppc_fly) moves without the player's
        // physics, and before the start there is no player.
        if (PortDebugFly() || g_pPlayerModel == NULL)
            break;
        if (SimStateCheckFlags(kSimPhysics)) {
            PlayerMotionUpdate((float)GetSimFrameTime());
            PhysUpdate((long)GetSimFrameTime());
        }
        break;
    case kMsgEnd:
        delete (tLoopClientData *)context;
        break;
    case kMsgAppInit:
        PhysListenToSim();
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x0052F790
static ILoopClient *PhysClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(PhysReceiveMessage, context, desc);
}

// Dromed.exe 0x006DC510 (the editor's Brush List constraint left out)
const sLoopClientDesc PhysicsLoopClientDesc = {
    &LOOPID_Physics,
    "Physics Client",
    0x4000,
    kMsgEnd | kMsgNormalFrame | kMsgPauseFrame | kMsgsMode | kMsgDatabase | kMsgAppInit | kMsgAppTerm,
    kLCF_Callback,
    { PhysClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainAfter, &LOOPID_AI }, kMsgsFrame },
        { { kConstrainAfter, &LOOPID_ObjSys }, kMsgAppInit | kMsgAppTerm },
        { { kConstrainAfter, &LOOPID_WR }, kMsgAppInit | kMsgAppTerm },
        { { kConstrainAfter, &LOOPID_Room }, kMsgAppInit | kMsgAppTerm },
        { { kConstrainBefore, &LOOPID_ObjSys }, kMsgDatabase },
        { { kConstrainBefore, &LOOPID_Player }, kMsgsFrame },
        { { kConstrainBefore, &LOOPID_SimLoop }, kMsgsFrame },
        { { kConstrainBefore, &LOOPID_ObjSys }, kMsgsFrame },
    }
};

// Dromed.exe 0x006DC5E0
const sLoopClientDesc PhysicsBaseLoopClientDesc = {
    &LOOPID_PhysicsBase,
    "Physics Base Client",
    0x4000,
    kMsgEnd | kMsgDatabase,
    kLCF_Callback,
    { PhysClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainBefore, &LOOPID_ObjSys }, kMsgDatabase },
    }
};
