// Thief PPC: src\dark\drksloop.cpp (Dromed.exe module drksloop.obj),
// "Dark Simulation": Dark's sim frame after the physics and the player,
// its part of entering and leaving the game mode, and Dark's init.
//
// Not reconstructed yet: Dark's sound frame, the bow's and the weapons'
// attacks, the lock picking's frame, the quick load check at the frame's
// end, and the database message (0x005A1530).

#include "loopids.h"

#include "drkgame.h"
#include "headmove.h"
#include "loopapi.h"
#include "loopmsg.h"
#include "objloop.h"
#include "phmod.h"
#include "PortDebug.h"
#include "simstate.h"

DEFINE_LG_GUID(LOOPID_DarkSim, 0x32F);

struct sDarkSimState {
    tLoopClientData context;
    int inGameMode; // the mode entered is the game mode
};

// Dromed.exe 0x005A13B0
static eLoopMessageResult DarkSimReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    sDarkSimState *state = (sDarkSimState *)context;

    switch (message) {
    case kMsgNormalFrame:
        // Port: the free camera (ppc_fly) has no player's head to move,
        // and before the start there is no player.
        if (PortDebugFly() || g_pPlayerModel == NULL)
            break;
        if (SimStateCheckFlags(kSimGameSpec))
            dark_sim_update_frame();
        break;
    case kMsgEnd:
        delete state;
        break;
    case kMsgEnterMode:
    case kMsgResumeMode:
        state->inGameMode = IsEqualGUID(((const sLoopTransition *)data)->to.pID, &LOOPID_GameMode);
        if (state->inGameMode) {
            headmoveInit();
            dark_start_gamemode(message == kMsgResumeMode);
        }
        break;
    case kMsgSuspendMode:
    case kMsgExitMode:
        if (state->inGameMode) {
            dark_end_gamemode(message == kMsgSuspendMode);
            state->inGameMode = FALSE;
        }
        break;
    case kMsgAppInit:
        dark_init_game();
        break;
    case kMsgAppTerm:
        dark_term_game();
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x005A1380
static ILoopClient *DarkSimClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    sDarkSimState *state = new sDarkSimState;

    state->context = data;
    state->inGameMode = FALSE;
    return CreateSimpleLoopClient(DarkSimReceiveMessage, state, desc);
}

// Dromed.exe 0x00781EE0
const sLoopClientDesc DarkSimLoopClientDesc = {
    &LOOPID_DarkSim,
    "Dark Simulation",
    0x4000,
    kMsgEnd | kMsgsFrame | kMsgsMode | kMsgLoad | kMsgAppInit | kMsgAppTerm,
    kLCF_Callback,
    { DarkSimClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainAfter, &LOOPID_Physics }, kMsgsFrame },
        { { kConstrainBefore, &LOOPID_SimLoop }, kMsgsFrame },
        { { kConstrainAfter, &LOOPID_UI }, kMsgsMode },
        { { kConstrainAfter, &LOOPID_Game }, kMsgsMode },
        { { kConstrainAfter, &LOOPID_ObjSys }, kMsgLoad },
        { { kConstrainAfter, &LOOPID_Biped }, kMsgAppInit | kMsgAppTerm },
        { { kConstrainBefore, &LOOPID_Biped }, kMsgsFrame },
        { { kConstrainAfter, &LOOPID_Player }, kMsgsFrame },
    }
};
