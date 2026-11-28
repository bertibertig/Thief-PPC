// Thief PPC: ..\src\miss01.scr, victory.scr, evidence.scr (miss01.osm,
// the training mission's module): gen.osm's 139 classes, then the
// mission's 30 (the TrainingTest family, VOManager, the victory and
// evidence checkers, the room classes). Reconstructed so far: gen's
// (gen.cpp) and PartnerPortController (miss01.h); the others wait on
// their engine systems (docs/todo.md, step 3.4).
//
// miss01.osm exports only _ScriptModuleInit@20 (0x1003FB3B) and imports
// nothing from other modules.

#include "miss01.h"

#include <string.h>

#include "gen.h"
#include "objscrpt.h"

// miss01.osm 0x100294B0 (1.37 compares the data with cMultiParm's
// operator==(int) and tests the other as a true_bool: both through the
// value as an int here).
void cScr_PartnerPortController::Update()
{
    if ((int)GetData("State") == 1 && !(int)GetData("PlayerIsInMe"))
        PostMessage(g_pObjectSrv->Named("PartnerPortcullis"), "TurnOff");
}

// miss01.osm 0x10029670
void cScr_PartnerPortController::OnMessage_(sScrMsg &msg, cMultiParm *pReply)
{
    if (stricmp(msg.message, "CloseNow") == 0) {
        SetData("State", 1);
        Update();
    }
    cScr_Room::OnMessage_(msg, pReply);
}

// miss01.osm 0x100295D0: the sim's start.
void cScr_PartnerPortController::OnSim_(sSimMsg &msg, cMultiParm *pReply)
{
    if (msg.starting) {
        SetData("PlayerIsInMe", 0);
        SetData("State", 0);
    }
    cScr_Room::OnSim_(msg, pReply);
}

// miss01.osm 0x100296F0
void cScr_PartnerPortController::OnPlayerRoomEnter_(sRoomMsg &msg, cMultiParm *pReply)
{
    SetData("PlayerIsInMe", 1);
    Update();
    cScr_Room::OnPlayerRoomEnter_(msg, pReply);
}

// miss01.osm 0x10029760
void cScr_PartnerPortController::OnPlayerRoomExit_(sRoomMsg &msg, cMultiParm *pReply)
{
    SetData("PlayerIsInMe", 0);
    Update();
    cScr_Room::OnPlayerRoomExit_(msg, pReply);
}

// gen's classes, then the mission's in 1.37's installer order (only the
// reconstructed ones).
static const sScrClassInstall g_aMiss01Classes[] = {
    GEN_SCRIPT_CLASSES,
    {"PartnerPortController", "Room", MakeScript<cScr_PartnerPortController>}, // 0x1004623A
};

static cScriptModule g_Miss01Module(g_aMiss01Classes, sizeof(g_aMiss01Classes) / sizeof(g_aMiss01Classes[0]));

// miss01.osm 0x1003FB3B (_ScriptModuleInit@20)
static BOOL Miss01ModuleInit(const char *pszName, IScriptMan *pScriptMan, tScriptPrintFunc pPrintFunc, IUnknown *,
                             IScriptModule **ppModule)
{
    return g_Miss01Module.ModuleInit(pszName, pScriptMan, pPrintFunc, ppModule);
}

static BOOL s_bMiss01Registered = ScriptModuleRegister("miss01", Miss01ModuleInit);
