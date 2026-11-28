// Thief PPC: ..\src\miss01.scr, victory.scr, evidence.scr (miss01.osm,
// the training mission's module): gen.osm's 139 classes, then the
// mission's 30 (the TrainingTest family, VOManager, the victory and
// evidence checkers, the room classes). Reconstructed so far: gen's
// (gen.cpp), TrainingTest, IntroTest, DoorLocker, PartnerPortController,
// Reporter, RoomReporter, DoorReporter and PhysReporter (miss01.h); the
// others wait on their engine systems (docs/todo.md, step 3.4).
//
// miss01.osm exports only _ScriptModuleInit@20 (0x1003FB3B) and imports
// nothing from other modules.

#include "miss01.h"

#include <stdio.h>
#include <string.h>

#include "engscrpt.h"
#include "gen.h"
#include "linkscpt.h"
#include "lockscpt.h"
#include "objscrpt.h"
#include "phscrpt.h"
#include "propscpt.h"

// 1.37's cScrStr of an object: its number (itoa).
static cScrStr ObjStr(ObjID obj)
{
    char number[12];

    sprintf(number, "%d", (int)obj);
    return cScrStr(number);
}

// miss01.osm 0x100217D0: the line to the voice-over manager.
void cScr_TrainingTest::VoiceOver(const cScrStr &line)
{
    SendMessage(g_pObjectSrv->Named("VOManager"), "VoiceOver", cMultiParm((const char *)line));
}

// miss01.osm 0x10021BE0, 0x10021C20, 0x10021C60: no.
true_bool cScr_TrainingTest::CheckForStart(const cScrStr &, const cMultiParm &, object) { return FALSE; }
true_bool cScr_TrainingTest::CheckForSuccess(const cScrStr &, const cMultiParm &, object) { return FALSE; }
true_bool cScr_TrainingTest::CheckForFailure(const cScrStr &, const cMultiParm &, object) { return FALSE; }

// miss01.osm 0x10021CA0, 0x10021CC0, 0x10021CE0: nothing.
void cScr_TrainingTest::Start() {}
void cScr_TrainingTest::Success() {}
void cScr_TrainingTest::Failure() {}

// miss01.osm 0x10021D00: the destination of the first ScriptParams link
// when its data is "Preceeds" (only the first link), else 0.
object cScr_TrainingTest::GetNextTest()
{
    linkref l;

    if (g_pLinkSrv->AnyExist(linkkind("ScriptParams"), object(self), object(0))) {
        l = g_pLinkSrv->GetOne(linkkind("ScriptParams"), object(self), object(0));
        if (ScrLinkGetData(l) == "Preceeds")
            return ScrLinkTo(l);
    }
    return object(0);
}

// miss01.osm 0x10021E80
void cScr_TrainingTest::OnSim_(sSimMsg &msg, cMultiParm *pReply)
{
    if (msg.starting)
        SetData("State", 0);
    cScr_RootScript::OnSim_(msg, pReply);
}

// miss01.osm 0x10021EF0: each message is printed; the checks in the
// order start, failure, success.
void cScr_TrainingTest::OnMessage_(sScrMsg &msg, cMultiParm *pReply)
{
    cScrStr name;
    object next;

    g_pDebugSrv->MPrint("Sender = ", ObjStr(msg.from), ", Message = ", msg.message, ", Data = ",
                        (const char *)static_cast<cMultiParm &>(msg.data), "", "");
    if (!g_pLockedSrv->IsLocked(object(self))) {
        if (CheckForStart(msg.message, msg.data, object(msg.from)) && (int)GetData("State") == 0) {
            name = g_pObjectSrv->GetName(object(self));
            g_pDebugSrv->MPrint("Test ", name, " starting.", "", "", "", "", "");
            SetData("State", 1);
            Start();
        } else if (CheckForFailure(msg.message, msg.data, object(msg.from)) && (int)GetData("State") == 1) {
            name = g_pObjectSrv->GetName(object(self));
            g_pDebugSrv->MPrint("Test ", name, " being failed.", "", "", "", "", "");
            Failure();
        } else if (CheckForSuccess(msg.message, msg.data, object(msg.from)) && (int)GetData("State") == 1) {
            name = g_pObjectSrv->GetName(object(self));
            g_pDebugSrv->MPrint("Test ", name, " succeeded.", "", "", "", "", "");
            SetData("State", 2);
            Success();
            next = GetNextTest();
            if (next != object(0) && g_pPropertySrv->Possessed(next, "Locked"))
                g_pPropertySrv->Set(next, "Locked", cMultiParm(0));
        }
    }
    cScr_RootScript::OnMessage_(msg, pReply);
}

// miss01.osm 0x10024140
true_bool cScr_IntroTest::CheckForStart(const cScrStr &msg, const cMultiParm &, object)
{
    return strcmp((const char *)msg, "SimStart") == 0;
}

// miss01.osm 0x100241D0
void cScr_IntroTest::Start()
{
    VoiceOver("INTRO_GREET");
    VoiceOver("INTRO_GENERAL");
    SetOneShotTimer("OpenDoor", 12.0f);
}

// miss01.osm 0x10024260
void cScr_IntroTest::OnSim_(sSimMsg &msg, cMultiParm *pReply)
{
    if (msg.starting)
        PostMessage(self, "SimStart");
    cScr_TrainingTest::OnSim_(msg, pReply);
}

// miss01.osm 0x100242F0
void cScr_IntroTest::OnTimer_(sScrTimerMsg &msg, cMultiParm *pReply)
{
    if (strcmp((const char *)msg.name, "OpenDoor") == 0)
        PostMessage(g_pObjectSrv->Named("IntroDoor"), "TurnOn");
    cScr_TrainingTest::OnTimer_(msg, pReply);
}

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

// miss01.osm 0x10029F70: as cScr_Reporter::GetCoordinator.
object cScr_DoorReporter::GetCoordinator()
{
    linkref l;

    if (g_pLinkSrv->AnyExist(linkkind("ScriptParams"), object(self), object(0))) {
        l = g_pLinkSrv->GetOne(linkkind("ScriptParams"), object(self), object(0));
        if (ScrLinkGetData(l) == "Coordinator")
            return ScrLinkTo(l);
    }
    return object(0);
}

// miss01.osm 0x1002A0A0
void cScr_DoorReporter::VoiceFlush()
{
    SendMessage(g_pObjectSrv->Named("VOManager"), "Flush");
}

// miss01.osm 0x1002A130
void cScr_DoorReporter::OnDoorOpening_(sDoorMsg &msg, cMultiParm *pReply)
{
    VoiceFlush();
    PostMessage(GetCoordinator(), "DoorOpen");
    cScr_StdDoor::OnDoorOpening_(msg, pReply);
}

// miss01.osm 0x1002A210: as cScr_Reporter::GetCoordinator.
object cScr_PhysReporter::GetCoordinator()
{
    linkref l;

    if (g_pLinkSrv->AnyExist(linkkind("ScriptParams"), object(self), object(0))) {
        l = g_pLinkSrv->GetOne(linkkind("ScriptParams"), object(self), object(0));
        if (ScrLinkGetData(l) == "Coordinator")
            return ScrLinkTo(l);
    }
    return object(0);
}

// miss01.osm 0x1002A340: to its contacts (cScript's BeginScript after).
void cScr_PhysReporter::OnBeginScript_(sScrMsg &msg, cMultiParm *pReply)
{
    g_pPhysSrv->SubscribeMsg(object(self), kContactMsg);
    cScript::OnBeginScript_(msg, pReply);
}

// miss01.osm 0x1002A390
void cScr_PhysReporter::OnPhysContactCreate_(sPhysMsg &msg, cMultiParm *pReply)
{
    PostMessage(GetCoordinator(), "PhysContactCreate");
    cScr_Physics::OnPhysContactCreate_(msg, pReply);
}

// miss01.osm 0x1002A420
void cScr_PhysReporter::OnPokeStimStimulus_(sStimMsg &, cMultiParm *)
{
    PostMessage(GetCoordinator(), "PokeStim");
}

// miss01.osm 0x1002A4A0
void cScr_PhysReporter::DoAddMsgMaps()
{
    cScr_Physics::DoAddMsgMaps();
    AddMsgMapEntry("PokeStimStimulus", SCRIPT_ROUTER(&cScr_PhysReporter::RoutePokeStimStimulus));
}

// miss01.osm 0x1002A4D0
void cScr_PhysReporter::RoutePokeStimStimulus(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnPokeStimStimulus_(*static_cast<sStimMsg *>(pMsg), pReply);
}

// gen's classes, then the mission's in 1.37's installer order (only the
// reconstructed ones).
static const sScrClassInstall g_aMiss01Classes[] = {
    GEN_SCRIPT_CLASSES,
    {"TrainingTest", "RootScript", MakeScript<cScr_TrainingTest>},             // 0x10045694
    {"IntroTest", "TrainingTest", MakeScript<cScr_IntroTest>},                 // 0x100457B0
    {"DoorLocker", "Room", MakeScript<cScr_DoorLocker>},                       // 0x10046002
    {"PartnerPortController", "Room", MakeScript<cScr_PartnerPortController>}, // 0x1004623A
    {"Reporter", "RootScript", MakeScript<cScr_Reporter>},                     // 0x100462C8
    {"RoomReporter", "Room", MakeScript<cScr_RoomReporter>},                   // 0x100463E4
    {"DoorReporter", "StdDoor", MakeScript<cScr_DoorReporter>},                // 0x10046472
    {"PhysReporter", "Physics", MakeScript<cScr_PhysReporter>},                // 0x10046500
};

static cScriptModule g_Miss01Module(g_aMiss01Classes, sizeof(g_aMiss01Classes) / sizeof(g_aMiss01Classes[0]));

// miss01.osm 0x1003FB3B (_ScriptModuleInit@20)
static BOOL Miss01ModuleInit(const char *pszName, IScriptMan *pScriptMan, tScriptPrintFunc pPrintFunc, IUnknown *,
                             IScriptModule **ppModule)
{
    return g_Miss01Module.ModuleInit(pszName, pScriptMan, pPrintFunc, ppModule);
}

static BOOL s_bMiss01Registered = ScriptModuleRegister("miss01", Miss01ModuleInit);
