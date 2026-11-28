// Thief PPC: ..\src\gen.scr (gen.osm, and the first 139 classes of
// miss01.osm): the reconstructed classes and gen.osm's module.
//
// 1.37 loads no gen.osm for the training (the mission names only
// miss01, which carries gen's classes); the module is registered under
// its name for missions and the editor's script_load that name it.

#include "gen.h"

#include <stdio.h>
#include <string.h>

#include "doorprop.h"
#include "linkscpt.h"
#include "lockscpt.h"
#include "objscrpt.h"
#include "propscpt.h"
#include "thief_platform.h"

// The door handlers: nothing.
void cScr_Door::OnDoorOpen_(sDoorMsg &, cMultiParm *) {}
void cScr_Door::OnDoorClose_(sDoorMsg &, cMultiParm *) {}
void cScr_Door::OnDoorOpening_(sDoorMsg &, cMultiParm *) {}
void cScr_Door::OnDoorClosing_(sDoorMsg &, cMultiParm *) {}
void cScr_Door::OnDoorHalt_(sDoorMsg &, cMultiParm *) {}

// miss01.osm 0x10003FF0
void cScr_Door::DoAddMsgMaps()
{
    cScr_RootScript::DoAddMsgMaps();
    AddMsgMapEntry("DoorOpen", SCRIPT_ROUTER(&cScr_Door::RouteDoorOpen));
    AddMsgMapEntry("DoorClose", SCRIPT_ROUTER(&cScr_Door::RouteDoorClose));
    AddMsgMapEntry("DoorOpening", SCRIPT_ROUTER(&cScr_Door::RouteDoorOpening));
    AddMsgMapEntry("DoorClosing", SCRIPT_ROUTER(&cScr_Door::RouteDoorClosing));
    AddMsgMapEntry("DoorHalt", SCRIPT_ROUTER(&cScr_Door::RouteDoorHalt));
}

void cScr_Door::RouteDoorOpen(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnDoorOpen_(*static_cast<sDoorMsg *>(pMsg), pReply);
}

void cScr_Door::RouteDoorClose(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnDoorClose_(*static_cast<sDoorMsg *>(pMsg), pReply);
}

void cScr_Door::RouteDoorOpening(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnDoorOpening_(*static_cast<sDoorMsg *>(pMsg), pReply);
}

void cScr_Door::RouteDoorClosing(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnDoorClosing_(*static_cast<sDoorMsg *>(pMsg), pReply);
}

void cScr_Door::RouteDoorHalt(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnDoorHalt_(*static_cast<sDoorMsg *>(pMsg), pReply);
}

// miss01.osm 0x10005A10: SynchUp to every object a ScriptParams link
// with the data "Double" points to.
void cScr_StdDoor::PingDoubles()
{
    g_pLinkSrv->BroadcastOnAllLinks(object(self), "SynchUp", linkkind("ScriptParams"), cMultiParm("Double"));
}

// miss01.osm 0x10005B30: the state a moving door is heading for
// (closing: closed, opening: open).
int cScr_StdDoor::TargState(int state)
{
    if (state == kDoorClosing)
        return kDoorClosed;
    if (state == kDoorOpening)
        return kDoorOpen;
    return state;
}

// miss01.osm 0x10005B70 (StateTags 0x10046D90: the names by door
// action): the schema tags of a change from prevAction to action; the
// "PlayerFrob" data is cleared once the door has stopped.
void cScr_StdDoor::StateChangeTags(int action, int prevAction, char *pszTags, int size)
{
    static const char *const s_apszStateTags[] = {"Open", "Closed", "Opening", "Closing", "Halted"};
    const char *now = (action >= 0 && action <= 4) ? s_apszStateTags[action] : "";
    const char *old = (prevAction >= 0 && prevAction <= 4) ? s_apszStateTags[prevAction] : "";

    snprintf(pszTags, size, "Event StateChange, OpenState %s, OldOpenState %s", now, old);
    if (action != sDoorMsg::kOpening && action != sDoorMsg::kClosing)
        ClearData("PlayerFrob");
}

// Sound.PlayEnvSchema(self, tags, self, 0, ...) in each door handler:
// step 7.
void cScr_StdDoor::PlayStateChange(sDoorMsg &msg)
{
    static int s_bLogged;
    char tags[96];

    StateChangeTags(msg.ActionType, msg.PrevActionType, tags, sizeof(tags));
    if (!s_bLogged) {
        s_bLogged = TRUE;
        ThiefLog("StdDoor: door schemas not played (step 7): obj %d \"%s\"\n", (int)self, tags);
    }
}

// miss01.osm 0x10005ED0
void cScr_StdDoor::OnNowLocked_(sScrMsg &msg, cMultiParm *pReply)
{
    PingDoubles();
    g_pDoorSrv->CloseDoor(object(self));
    cScr_RootScript::OnNowLocked_(msg, pReply);
}

// miss01.osm 0x10005F30
void cScr_StdDoor::OnNowUnlocked_(sScrMsg &msg, cMultiParm *pReply)
{
    PingDoubles();
    g_pDoorSrv->OpenDoor(object(self));
    cScr_RootScript::OnNowUnlocked_(msg, pReply);
}

// miss01.osm 0x10005F90: a locked, closed door only plays its reject
// schema ("Event Reject, Operation OpenDoor", step 7); else the door
// toggles, remembering a frob by the player ("PlayerFrob").
void cScr_StdDoor::OnFrobWorldEnd_(sFrobMsg &msg, cMultiParm *pReply)
{
    if (g_pLockedSrv->IsLocked(object(self)) && g_pDoorSrv->GetDoorState(object(self)) == kDoorClosed) {
        ThiefLog("StdDoor: obj %d locked, reject schema not played (step 7)\n", (int)self);
    } else {
        if (object(msg.SrcObjId) == g_pObjectSrv->Named("Player"))
            SetData("PlayerFrob", 0);
        g_pDoorSrv->ToggleDoor(object(self));
    }
    cScr_RootScript::OnFrobWorldEnd_(msg, pReply);
}

// miss01.osm 0x10006440
void cScr_StdDoor::OnDoorOpen_(sDoorMsg &msg, cMultiParm *)
{
    PlayStateChange(msg);
}

// miss01.osm 0x10006350
void cScr_StdDoor::OnDoorClose_(sDoorMsg &msg, cMultiParm *)
{
    PlayStateChange(msg);
}

// miss01.osm 0x100061F0
void cScr_StdDoor::OnDoorOpening_(sDoorMsg &msg, cMultiParm *)
{
    PingDoubles();
    PlayStateChange(msg);
}

// miss01.osm 0x100062A0
void cScr_StdDoor::OnDoorClosing_(sDoorMsg &msg, cMultiParm *)
{
    PingDoubles();
    PlayStateChange(msg);
}

// miss01.osm 0x10006140
void cScr_StdDoor::OnDoorHalt_(sDoorMsg &msg, cMultiParm *)
{
    PlayStateChange(msg);
}

// miss01.osm 0x100068D0 (no call of the base: the message ends here).
// SynchUp: a double changed; the door heads where its sender heads.
void cScr_StdDoor::OnMessage_(sScrMsg &msg, cMultiParm *)
{
    if (stricmp(msg.message, "TurnOn") == 0 || stricmp(msg.message, "Open") == 0) {
        g_pDoorSrv->OpenDoor(object(self));
        return;
    }
    if (stricmp(msg.message, "TurnOff") == 0 || stricmp(msg.message, "Close") == 0) {
        g_pDoorSrv->CloseDoor(object(self));
        return;
    }
    if (stricmp(msg.message, "PlayerToolFrob") == 0) {
        SetData("PlayerFrob", 0);
        return;
    }
    if (stricmp(msg.message, "SynchUp") == 0) {
        int target = TargState(g_pDoorSrv->GetDoorState(object(msg.from)));
        int own = TargState(g_pDoorSrv->GetDoorState(object(self)));

        if (own == target)
            return;
        if (target == kDoorClosed)
            g_pDoorSrv->CloseDoor(object(self));
        else
            g_pDoorSrv->OpenDoor(object(self));
    }
}

// miss01.osm 0x10006B40
void cScr_ToggleDoor::OnMessage_(sScrMsg &msg, cMultiParm *pReply)
{
    if (stricmp(msg.message, "TurnOn") == 0 || stricmp(msg.message, "TurnOff") == 0) {
        g_pDoorSrv->ToggleDoor(object(self));
        return;
    }
    cScr_StdDoor::OnMessage_(msg, pReply);
}

// miss01.osm 0x10007680
void cScr_Lock::OnMessage_(sScrMsg &msg, cMultiParm *pReply)
{
    if (g_pPropertySrv->Possessed(object(self), "Locked")) {
        if (stricmp(msg.message, "TurnOn") == 0 || stricmp(msg.message, "Lock") == 0)
            g_pPropertySrv->Set(object(self), "Locked", cMultiParm(1));
        else if (stricmp(msg.message, "TurnOff") == 0 || stricmp(msg.message, "Unlock") == 0)
            g_pPropertySrv->Set(object(self), "Locked", cMultiParm(0));
    }
    cScr_RootScript::OnMessage_(msg, pReply);
}

// miss01.osm 0x10017CC0
void cScr_JAccuse::OnSlain_(sSlayMsg &msg, cMultiParm *pReply)
{
    object culprit(msg.culprit);
    object player = g_pObjectSrv->Named("Player");
    true_bool accuse(FALSE);

    if (g_pLinkSrv->AnyExist(linkkind("CulpableFor"), player, object(self)))
        accuse = TRUE;
    if (culprit == player)
        accuse = TRUE;
    else if (culprit != object(0) && g_pLinkSrv->AnyExist(linkkind("CulpableFor"), player, culprit))
        accuse = TRUE;
    if (accuse)
        PostMessage(player, "J'Accuse");
    cScr_RootScript::OnSlain_(msg, pReply);
}

// gen.h GEN_SCRIPT_CLASSES.
const sScrClassInstall g_aGenClasses[] = { GEN_SCRIPT_CLASSES };
const uint g_nGenClasses = sizeof(g_aGenClasses) / sizeof(g_aGenClasses[0]);

static cScriptModule g_GenModule(g_aGenClasses, sizeof(g_aGenClasses) / sizeof(g_aGenClasses[0]));

// gen.osm's _ScriptModuleInit@20
static BOOL GenModuleInit(const char *pszName, IScriptMan *pScriptMan, tScriptPrintFunc pPrintFunc, IUnknown *,
                          IScriptModule **ppModule)
{
    return g_GenModule.ModuleInit(pszName, pScriptMan, pPrintFunc, ppModule);
}

static BOOL s_bGenRegistered = ScriptModuleRegister("gen", GenModuleInit);
