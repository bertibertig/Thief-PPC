// Thief PPC: ..\src\miss01.scr, victory.scr, evidence.scr (miss01.osm,
// the training mission's module): gen.osm's 139 classes, then the
// mission's 30 (the TrainingTest family, VOManager, the victory and
// evidence checkers, the room classes). Reconstructed so far: gen's
// (gen.cpp), DoorLocker, PartnerPortController, Reporter and
// RoomReporter (miss01.h); the others wait on their engine systems
// (docs/todo.md, step 3.4).
//
// miss01.osm exports only _ScriptModuleInit@20 (0x1003FB3B) and imports
// nothing from other modules.

#include "miss01.h"

#include <stdio.h>
#include <string.h>

#include "engscrpt.h"
#include "gen.h"
#include "linkscpt.h"
#include "objscrpt.h"
#include "propscpt.h"

// miss01.osm 0x100285A0
void cScr_DoorLocker::OnPlayerRoomEnter_(sRoomMsg &msg, cMultiParm *pReply)
{
    char number[12];
    object door;

    if (!g_pLinkSrv->AnyExist(linkkind("ControlDevice"), object(self), object(0))) {
        // 1.37's cScrStr of an object: its number (itoa).
        sprintf(number, "%d", (int)self);
        g_pDebugSrv->MPrint(" *** Warning: Room ", number,
                            " requires a ControlDevice link to a door for script DoorLocker to work.", "", "", "",
                            "", "");
    } else {
        door = ScrLinkTo(g_pLinkSrv->GetOne(linkkind("ControlDevice"), object(self), object(0)));
        g_pPropertySrv->Set(door, "Locked", cMultiParm(1));
        PostMessage(door, "TurnOff");
        if (g_pPropertySrv->Possessed(door, "KeyDst"))
            g_pPropertySrv->Set(door, "KeyDst", "RegionMask", cMultiParm(0));
    }
    cScr_Room::OnPlayerRoomEnter_(msg, pReply);
}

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

// miss01.osm 0x10029820: the destination of the object's first
// ScriptParams link when its data is "Coordinator" (only the first link
// is looked at), else 0.
object cScr_Reporter::GetCoordinator()
{
    linkref l;

    if (g_pLinkSrv->AnyExist(linkkind("ScriptParams"), object(self), object(0))) {
        l = g_pLinkSrv->GetOne(linkkind("ScriptParams"), object(self), object(0));
        if (ScrLinkGetData(l) == "Coordinator")
            return ScrLinkTo(l);
    }
    return object(0);
}

// miss01.osm 0x10029950
void cScr_Reporter::OnFrobWorldEnd_(sFrobMsg &msg, cMultiParm *pReply)
{
    PostMessage(GetCoordinator(), "ScrFrobWorldEnd");
    cScr_RootScript::OnFrobWorldEnd_(msg, pReply);
}

// miss01.osm 0x100299E0
void cScr_Reporter::OnWorldSelect_(sScrMsg &msg, cMultiParm *pReply)
{
    PostMessage(GetCoordinator(), "ScrWorldSelect");
    cScr_RootScript::OnWorldSelect_(msg, pReply);
}

// miss01.osm 0x10029CD0: as cScr_Reporter::GetCoordinator.
object cScr_RoomReporter::GetCoordinator()
{
    linkref l;

    if (g_pLinkSrv->AnyExist(linkkind("ScriptParams"), object(self), object(0))) {
        l = g_pLinkSrv->GetOne(linkkind("ScriptParams"), object(self), object(0));
        if (ScrLinkGetData(l) == "Coordinator")
            return ScrLinkTo(l);
    }
    return object(0);
}

// miss01.osm 0x10029E00
void cScr_RoomReporter::OnPlayerRoomEnter_(sRoomMsg &msg, cMultiParm *pReply)
{
    PostMessage(GetCoordinator(), "PlayerRoomEnter");
    cScr_Room::OnPlayerRoomEnter_(msg, pReply);
}

// miss01.osm 0x10029E90
void cScr_RoomReporter::OnPlayerRoomExit_(sRoomMsg &msg, cMultiParm *pReply)
{
    PostMessage(GetCoordinator(), "PlayerRoomExit");
    cScr_Room::OnPlayerRoomExit_(msg, pReply);
}

// gen's classes, then the mission's in 1.37's installer order (only the
// reconstructed ones).
static const sScrClassInstall g_aMiss01Classes[] = {
    GEN_SCRIPT_CLASSES,
    {"DoorLocker", "Room", MakeScript<cScr_DoorLocker>},                       // 0x10046002
    {"PartnerPortController", "Room", MakeScript<cScr_PartnerPortController>}, // 0x1004623A
    {"Reporter", "RootScript", MakeScript<cScr_Reporter>},                     // 0x100462C8
    {"RoomReporter", "Room", MakeScript<cScr_RoomReporter>},                   // 0x100463E4
};

static cScriptModule g_Miss01Module(g_aMiss01Classes, sizeof(g_aMiss01Classes) / sizeof(g_aMiss01Classes[0]));

// miss01.osm 0x1003FB3B (_ScriptModuleInit@20)
static BOOL Miss01ModuleInit(const char *pszName, IScriptMan *pScriptMan, tScriptPrintFunc pPrintFunc, IUnknown *,
                             IScriptModule **ppModule)
{
    return g_Miss01Module.ModuleInit(pszName, pScriptMan, pPrintFunc, ppModule);
}

static BOOL s_bMiss01Registered = ScriptModuleRegister("miss01", Miss01ModuleInit);
