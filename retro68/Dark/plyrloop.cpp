// Thief PPC: src\sim\plyrloop.cpp (Dromed.exe module plyrloop.obj), the
// player object's loop client: each frame the player's camera follows its
// object, then the player's mode and movement (footsteps, landing).
//
// Not reconstructed yet: PlayerCreate's own work and PlayerDestroy (the
// player object from the start marker and the Garrett archetype), the
// player factory
// relation, the player commands, PlayerModeUpdate, the camera (camera.c;
// UnportedGame.cpp stands in for CameraUpdate and places the player at the
// start position and at each goto), the moving terrain, and the database
// message's load, save and post load parts (the player mode block, the
// player object's ID, OldPlayer).

#include "loopids.h"
#include "plyrloop.h"

#include "appagg.h"
#include "dbasemsg.h"
#include "loopapi.h"
#include "loopmsg.h"
#include "objloop.h"
#include "phmod.h"
#include "PortDebug.h"
#include "simman.h"
#include "simtime.h"
#include "UnportedGame.h"
#include "UnportedMission.h"

DEFINE_LG_GUID(LOOPID_Player, 0x32A);

// Dromed.exe 0x00438D60: the player object from the mission's player
// factory (the start marker). Port: the stand-in builds the renderer's
// objects, the creatures and the models from the object system (after
// the difficulty's preparation removed objects), and puts the camera at
// the start marker; CameraUpdate's stand-in creates the player's physics
// there.
void PlayerCreate(void)
{
    StandInPlayerCreate();
}

// Dromed.exe 0x00438FA0: on the sim's start (and resume) the player is
// created if there is none, and put where the editor's camera is unless
// persistent_player_pos. Port: the player comes from the start position
// in CameraUpdate's stand-in.
static void PlayerSimListener(const sDispatchMsg *msg, const sDispatchListenerDesc *)
{
    if (msg->kind != kSimInit && msg->kind != kSimResume)
        return;
}

// 0x006ACC00: start and resume.
static const sDispatchListenerDesc kPlayerSimListenerDesc = { &LOOPID_Player, kSimInit | kSimResume,
                                                              PlayerSimListener, NULL };

// Dromed.exe 0x00439220
static void PlayerListenToSim(void)
{
    ISimManager *simMan = AppGetObj(ISimManager);

    simMan->Listen(&kPlayerSimListenerDesc);
    SafeRelease(simMan);
}

// Dromed.exe 0x00439200
static void PlayerUnlistenToSim(void)
{
    ISimManager *simMan = AppGetObj(ISimManager);

    simMan->Unlisten(&LOOPID_Player);
    SafeRelease(simMan);
}

// Dromed.exe 0x00439250 (reset only, see above)
static void PlayerDatabaseMsg(const sDatabaseMsg *msg)
{
    if (DB_MSG(msg->msg) == kDatabaseReset) {
        PlayerMovementReset();
        PlayerModeReset();
    }
}

// Dromed.exe 0x004390F0
static eLoopMessageResult PlayerReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    switch (message) {
    case kMsgNormalFrame:
    case kMsgPauseFrame:
        CameraUpdate();
        // PlayerModeUpdate()
        // Port: not while the camera flies.
        if (IsSimTimePassing() && !PortDebugFly())
            PlayerMovementUpdate();
        break;
    case kMsgEnd:
        delete (tLoopClientData *)context;
        break;
    case kMsgDatabase:
        PlayerDatabaseMsg((const sDatabaseMsg *)data);
        break;
    case kMsgAppInit:
        PlayerListenToSim();
        break;
    case kMsgAppTerm:
        PlayerUnlistenToSim();
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x004390C0
static ILoopClient *PlayerClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(PlayerReceiveMessage, context, desc);
}

// Dromed.exe 0x006ACC70
const sLoopClientDesc PlayerLoopClientDesc = {
    &LOOPID_Player,
    "Player Object Client",
    0x4000,
    kMsgEnd | kMsgsFrame | kMsgDatabase | kMsgAppInit | kMsgAppTerm,
    kLCF_Callback,
    { PlayerClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainBefore, &LOOPID_Biped }, kMsgNormalFrame | kMsgPauseFrame },
        { { kConstrainAfter, &LOOPID_ObjSys }, kMsgDatabase },
        { { kConstrainBefore, &LOOPID_SimLoop }, kMsgNormalFrame | kMsgPauseFrame },
    }
};
