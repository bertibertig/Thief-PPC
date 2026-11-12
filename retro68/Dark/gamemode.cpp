// Thief PPC: src\framewrk\gamemode.c (Dromed.exe module gamemode.obj), the
// game mode: its clients (screen, ui, the sim's systems, rendering) and
// the generic game mode client, which owns the game's sim state while the
// mode runs and puts the game's input handler in place.
//
// Left out of the client: the start/shutdown mode parts not
// reconstructed yet (PhysWakeUpAll, GameCreateGUI/GameDestroyGUI, the
// meta sound, PhysUpdateProperties, the sound objects' cleanup,
// ScriptSoundEnterModeHack), the root region, pal_update, the ui style
// (uiGameStyleSetup and the "game_" style), the SFX mode, the screen
// mode's config ("game_" screen mode, scrnmode.cpp), the game mode keys
// (playtest, 0x006A2D28) and the frame time histogram (histo_stats).

#include "loopids.h"

#include <stddef.h>

#include "appagg.h"
#include "cfgtool.h"
#include "event.h"
#include "gen_bind.h"
#include "loopapi.h"
#include "loopmsg.h"
#include "objloop.h"
#include "simstate.h"

DEFINE_LG_GUID(LOOPID_GameMode, 0x325);
DEFINE_LG_GUID(LOOPID_Game, 0x326);

// The game's sim state: every flag set (0x006A2D20).
static SimState s_GameSimState = { 0xFFFFFFFF };

// 0x006A2DB8
static tLoopClientID *s_GameModeClients[] = {
    &GUID_NULL, // the game's
    &LOOPID_ScrnMan,
    &LOOPID_UI,
    &LOOPID_Game,
    &LOOPID_Biped,
    &LOOPID_AI,
    &LOOPID_Player,
    &LOOPID_Physics,
    &LOOPID_SimLoop,
    &LOOPID_Sound,
    &LOOPID_Render,
    &LOOPID_Schema,
};

// Dromed.exe 0x006A2DE8
sLoopModeDesc GameLoopMode = {
    { &LOOPID_GameMode, "Game Mode" },
    s_GameModeClients,
    sizeof(s_GameModeClients) / sizeof(s_GameModeClients[0])
};

// 0x006A2E18: the screen manager's and the ui's data (the screen mode
// and the ui's context; the port's screen manager takes its mode from the
// config, UnportedScreen.cpp).
static sLoopModeInitParm s_GameModeInit[] = {
    { &LOOPID_ScrnMan, NULL },
    { &LOOPID_UI, NULL },
    { NULL, NULL }
};

// 0x006A2E30
static sLoopInstantiator s_GameModeInstantiator = { &LOOPID_GameMode, 0, s_GameModeInit };

// Dromed.exe 0x00415620: the game mode to start (minorMode -1 keeps the
// last one). The original also takes a screen mode to set first.
sLoopInstantiator *DescribeGameMode(int minorMode)
{
    if (minorMode != -1)
        s_GameModeInstantiator.minorMode = minorMode;
    return &s_GameModeInstantiator;
}

// Dromed.exe 0x00415660
void GameModeSetGameSpecClient(tLoopClientID *id)
{
    s_GameModeClients[0] = id;
}

struct sGameClientState {
    tLoopClientData context;
    SimState *oldSim;
    int firstFrame;
};

// Dromed.exe 0x00415AC0 (resume_mode, in part): no pointer in the game.
static void ResumeMode(void)
{
    uiHideMouse(NULL);
}

// Dromed.exe 0x00415AF0 (suspend_mode, in part)
static void SuspendMode(void)
{
    uiShowMouse(NULL);
}

// Dromed.exe 0x004156A0
static eLoopMessageResult GameReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    static int s_bOnce; // 0x007B3E44
    sGameClientState *state = (sGameClientState *)context;
    ILoop *loop;

    switch (message) {
    case kMsgNormalFrame:
        if (state->firstFrame) {
            if (!s_bOnce)
                process_config_scripts("game_script");
            s_bOnce = TRUE;
            process_config_scripts("game_always_script");
            state->firstFrame = FALSE;
        }
        break;
    case kMsgEnd:
        delete state;
        break;
    case kMsgEnterMode:
        loop = AppGetObj(ILoop);
        loop->SetProfile(kMsgNormalFrame, NULL);
        SafeRelease(loop);
        state->oldSim = SimStateGet();
        SimStateSet(&s_GameSimState);
        state->firstFrame = TRUE;
        // fall through
    case kMsgResumeMode:
        // HotkeyContext = 1 (the game's key context).
        InstallIBHandler(1, UI_EVENT_KBD_RAW | UI_EVENT_MOUSE | UI_EVENT_MOUSE_MOVE | UI_EVENT_JOY, TRUE);
        ResumeMode();
        break;
    case kMsgExitMode:
        loop = AppGetObj(ILoop);
        loop->SetProfile(0, NULL);
        SafeRelease(loop);
        SimStateSet(state->oldSim);
        // fall through
    case kMsgSuspendMode:
        RemoveIBHandler();
        SuspendMode();
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x00415670
static ILoopClient *GameClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    sGameClientState *state = new sGameClientState;

    state->context = data;
    state->oldSim = NULL;
    state->firstFrame = FALSE;
    return CreateSimpleLoopClient(GameReceiveMessage, state, desc);
}

// Dromed.exe 0x006A2E40
const sLoopClientDesc GameLoopClientDesc = {
    &LOOPID_Game,
    "Generic Game Mode Client",
    0x4000,
    kMsgEnd | kMsgsFrame | kMsgsMode | kMsgAppInit | kMsgAppTerm | kMsgVisual,
    kLCF_Callback,
    { GameClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainAfter, &LOOPID_ScrnMan }, kMsgsFrame | kMsgsMode },
        { { kConstrainAfter, &LOOPID_UI }, kMsgsMode },
        { { kConstrainAfter, &LOOPID_Biped }, kMsgsMode },
        { { kConstrainAfter, &LOOPID_Player }, kMsgsMode },
        { { kConstrainAfter, &LOOPID_ObjSys }, kMsgsMode },
    }
};
