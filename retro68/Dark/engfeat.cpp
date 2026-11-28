// Thief PPC: src\engfeat\engfeat.cpp (Dromed.exe module engfeat.obj), the
// engine features' loop client ("Engine Features", LOOPID_EngineFeatures)
// in its own mode (LOOPID_EngineFeatClients), which the Dark base mode
// names: on the application's init it makes the game's feature
// properties and starts the script manager (IScriptMan::GameInit), on
// each sim frame it pumps the script messages, on the mission's database
// messages it loads and saves the script state (SCRIPTSTATE) and runs
// the script manager's post-load step, and on the application's end it
// ends the script manager (GameEnd).
//
// Reconstructed so far: the script parts (CreateScriptProp, GameInit /
// GameEnd, PumpMessages, ScriptStateLoad/Save, PostLoad), the door
// properties (RotDoorPropertyInit, TransDoorPropertyInit) and the sim
// listener (a no-op in 1.37). Left out until their systems come: the
// other ~28 inits and terms of EngineFeaturesInit/Term (hit points, self
// lit, shadows, tweqs, weapons, frob, locks, contrast, panels,
// inventory, pick, quest reactions, flow groups, bash, door reports, the
// act/react propagators), the tweqs and self lit/shadow updates of the
// sim frame, PlaytestFrame, the post-load's lock rebuild, door
// visibility and the player's weapon, the containment's database
// messages, and the render client "Engine Render Features"
// (LOOPID_EngineRenderFeatures: ContrastUpdate at the end of a rendered
// frame); the mode keeps its ID, which the dispatcher skips.

#include "engfeat.h"

#include "appagg.h"
#include "dbasemsg.h"
#include "doorprop.h"
#include "loopapi.h"
#include "loopids.h"
#include "loopmsg.h"
#include "objloop.h"
#include "scrptapi.h"
#include "scrptprp.h"
#include "scrptst.h"
#include "simman.h"
#include "simstate.h"

DEFINE_LG_GUID(LOOPID_EngineFeatures, 0x334);
DEFINE_LG_GUID(LOOPID_EngineFeatClients, 0x333);

static tLoopClientCookie s_FactoryCookie; // 0x007DBC48
static IScriptMan *s_pScriptMan;          // 0x007DBC4C

// Dromed.exe 0x0055FC20 (shared, empty): the engine features have nothing
// to do on the sim's start, resume or suspend.
static void EngineFeaturesSimMsg(const sDispatchMsg *, const sDispatchListenerDesc *)
{
}

// Dromed.exe 0x006C9590
static const sDispatchListenerDesc s_SimListener = { &LOOPID_EngineFeatures, kSimInit | kSimResume | kSimSuspend,
                                                     EngineFeaturesSimMsg, NULL };

// Dromed.exe 0x004BA230
static void EngineFeaturesListenSim(void)
{
    ISimManager *simMan = AppGetObj(ISimManager);

    simMan->Listen(&s_SimListener);
    SafeRelease(simMan);
}

// Dromed.exe 0x004BA050: the properties first, the script manager's
// GameInit last.
static void EngineFeaturesInit(void)
{
    CreateScriptProp();
    // HitPointsPropInit ... ScriptCommandsInit, PlaytestInitReal: left
    // out, but the doors'.
    RotDoorPropertyInit();
    TransDoorPropertyInit();
    EngineFeaturesListenSim();
    // invLimbInit ... MediaPropagatorInit, the culpability relations
    // (0x004BA140): left out.
    s_pScriptMan = AppGetObj(IScriptMan);
    s_pScriptMan->GameInit();
    // The containment system (0x007DBC70): left out.
}

// Dromed.exe 0x004BA190
static void EngineFeaturesTerm(void)
{
    // EngineLockTerm ... TermDoorReports: left out, but the doors'.
    RotDoorPropertyTerm();
    TransDoorPropertyTerm();
    s_pScriptMan->GameEnd();
    SafeRelease(s_pScriptMan);
}

// Dromed.exe 0x004BA260
static void EngineFeaturesUpdateSimFrame(void)
{
    s_pScriptMan->PumpMessages();
    // RunAllTweqs(GetSimFrameTime()), SelfLitUpdateAll, ShadowUpdateAll:
    // left out.
}

// Dromed.exe 0x004BA340: only the mission partition has script state.
static void EngineFeaturesDatabaseMsg(const sDatabaseMsg *msg)
{
    switch (DB_MSG(msg->msg)) {
    case kDatabaseLoad:
        if (msg->msg & kDBMission)
            ScriptStateLoad(msg->file);
        break;
    case kDatabaseSave:
        if (msg->msg & kDBMission)
            ScriptStateSave(msg->file);
        break;
    case kDatabasePostLoad:
        // PostLoadLockBuild, UnblockVisibilityForAllOpen: left out.
        if (msg->msg & kDBMission) {
            s_pScriptMan->PostLoad();
            ScriptPropLogSummary(); // port: once per mission load
        }
        // UnSetWeapon(gPlayerObj): left out.
        break;
    }
    // pContainSys->DatabaseMessage: left out.
}

// Dromed.exe 0x004BA2B0
static eLoopMessageResult EngineFeaturesReceiveMessage(void *, eLoopMessage message, tLoopMessageData data)
{
    ILoopManager *manager;

    switch (message) {
    case kMsgNormalFrame:
        if (SimStateCheckFlags(kSimGameSpec))
            EngineFeaturesUpdateSimFrame();
        // PlaytestFrame: left out (editor).
        break;
    case kMsgDatabase:
        EngineFeaturesDatabaseMsg((const sDatabaseMsg *)data);
        break;
    case kMsgAppInit:
        EngineFeaturesInit();
        break;
    case kMsgAppTerm:
        EngineFeaturesTerm();
        manager = AppGetObj(ILoopManager);
        manager->RemoveClientFactory(s_FactoryCookie);
        SafeRelease(manager);
        break;
    }
    return kLoopDispatchContinue;
}

extern const sLoopClientDesc EngineFeaturesLoopClientDesc;

// Dromed.exe 0x004BA290
static ILoopClient *EngineFeaturesClientFactory(const sLoopClientDesc *, tLoopClientData)
{
    return CreateSimpleLoopClient(EngineFeaturesReceiveMessage, NULL, &EngineFeaturesLoopClientDesc);
}

// Dromed.exe 0x006C95A0
const sLoopClientDesc EngineFeaturesLoopClientDesc = {
    &LOOPID_EngineFeatures,
    "Engine Features",
    0x4000,
    kMsgEnd | kMsgNormalFrame | kMsgPauseFrame | kMsgsMode | kMsgDatabase | kMsgAppInit | kMsgAppTerm,
    kLCF_Callback,
    { EngineFeaturesClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainBefore, &LOOPID_SimFinish }, kMsgNormalFrame | kMsgPauseFrame },
        { { kConstrainBefore, &LOOPID_AI }, kMsgAppInit | kMsgAppTerm },
        { { kConstrainAfter, &LOOPID_ObjSys }, kMsgAppInit | kMsgAppTerm },
        { { kConstrainAfter, &LOOPID_ObjSys }, kMsgDatabase },
    }
};

// Dromed.exe 0x006C96A8 (the render client 0x006C9628 left out)
static const sLoopClientDesc *s_ClientDescs[] = { &EngineFeaturesLoopClientDesc, NULL };

// Dromed.exe 0x006C96B8
static tLoopClientID *s_ModeClients[] = { &LOOPID_EngineFeatures, &LOOPID_EngineRenderFeatures };

// Dromed.exe 0x006C96C0 (1.37 gives it the Dark base mode's name)
static sLoopModeDesc s_EngineFeaturesMode = {
    { &LOOPID_EngineFeatClients, "Dark Base mode clients" },
    s_ModeClients,
    2
};

void EngineFeaturesCreate(void)
{
    ILoopClientFactory *factory = CreateLoopFactory(s_ClientDescs);
    ILoopManager *manager = AppGetObj(ILoopManager);

    manager->AddClientFactory(factory, &s_FactoryCookie);
    manager->AddMode(&s_EngineFeaturesMode);
    SafeRelease(factory);
    SafeRelease(manager);
}
