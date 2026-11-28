// Thief PPC: ..\src\gen.scr: gen.osm's script classes (139 in 1.37; the
// same 139 open miss01.osm). Reconstructed so far: Room (roomscr.h),
// Door, Physics, StdDoor, ToggleDoor, Lock, CollisionStick, JAccuse. The others wait on their
// engine systems (docs/todo.md, step 3.4).
#ifndef GEN_H
#define GEN_H

#include "drkscrpt.h"
#include "drscrpt.h"
#include "osmmsgs.h"
#include "phscrpt.h"
#include "roomscr.h"

// The classes in gen.osm's order, as the modules register them
// (RootScript first).
extern const sScrClassInstall g_aGenClasses[];
extern const uint g_nGenClasses;

// The same entries for the table of a module that carries gen's classes
// first (miss01.cpp). The installers of gen.scr in 1.37's order
// (RootScript at 0, Room at 2, Door at 3, Physics before StdDoor at 13,
// ToggleDoor at 14, Lock at 17, CollisionStick after it, JAccuse at 93 of
// 139); only the reconstructed ones.
#define GEN_SCRIPT_CLASSES                                                                           \
    {"RootScript", "EngineRootScript", MakeScript<cScr_RootScript>}, /* MakeRootScript 0x1004049E */  \
    {"Room", "RootScript", MakeScript<cScr_Room>},                   /* MakeRoom 0x10040628 */        \
    {"Door", "RootScript", MakeScript<cScr_Door>},                   /* MakeDoor 0x10040724 */        \
    {"Physics", "RootScript", MakeScript<cScr_Physics>},             /* MakePhysics 0x10040B14 */     \
    {"StdDoor", "Door", MakeScript<cScr_StdDoor>},                   /* MakeStdDoor 0x10040FB2 */     \
    {"ToggleDoor", "StdDoor", MakeScript<cScr_ToggleDoor>},          /* MakeToggleDoor 0x10041040 */  \
    {"Lock", "RootScript", MakeScript<cScr_Lock>},                   /* MakeLock 0x100411EA */        \
    {"CollisionStick", "Physics", MakeScript<cScr_CollisionStick>},  /* 0x100426E0 */                 \
    {"JAccuse", "RootScript", MakeScript<cScr_JAccuse>}              /* MakeJAccuse 0x10043C82 */

// Door (rel_h's drscrpt.h; base RootScript; constructor miss01.osm
// 0x10003F20, DoAddMsgMaps 0x10003FF0, GetClassName 0x10004160): the
// base of the door scripts. It routes the door messages the door
// physics sends (Dark/drscrpt.h sDoorMsg) to handlers that do nothing
// (vtable 0xB4..0xC4).
class cScr_Door : public cScr_RootScript {
public:
    cScr_Door(const char *pszName, ObjID iHostObjId) : cScr_RootScript(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "Door"; }

protected:
    virtual void OnDoorOpen_(sDoorMsg &msg, cMultiParm *pReply);    // miss01.osm 0x10003F50
    virtual void OnDoorClose_(sDoorMsg &msg, cMultiParm *pReply);   // miss01.osm 0x10003F70
    virtual void OnDoorOpening_(sDoorMsg &msg, cMultiParm *pReply); // miss01.osm 0x10003F90
    virtual void OnDoorClosing_(sDoorMsg &msg, cMultiParm *pReply); // miss01.osm 0x10003FB0
    virtual void OnDoorHalt_(sDoorMsg &msg, cMultiParm *pReply);    // miss01.osm 0x10003FD0
    virtual void DoAddMsgMaps();

private:
    void RouteDoorOpen(sScrMsg *pMsg, cMultiParm *pReply);    // miss01.osm 0x10004070
    void RouteDoorClose(sScrMsg *pMsg, cMultiParm *pReply);   // miss01.osm 0x100040A0
    void RouteDoorOpening(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x100040D0
    void RouteDoorClosing(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10004100
    void RouteDoorHalt(sScrMsg *pMsg, cMultiParm *pReply);
};

// Physics (rel_h's phscrpt.h; base RootScript; constructor miss01.osm
// 0x100045E0, DoAddMsgMaps 0x10004730): the base of the scripts that take
// the physics' messages (Dark/phscrpt.h sPhysMsg; only to objects
// subscribed through the Physics service). Its handlers (vtable
// 0xB4..0xD4) do nothing.
class cScr_Physics : public cScr_RootScript {
public:
    cScr_Physics(const char *pszName, ObjID iHostObjId) : cScr_RootScript(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "Physics"; }

protected:
    virtual void OnPhysFellAsleep_(sPhysMsg &msg, cMultiParm *pReply);      // miss01.osm 0x10004610
    virtual void OnPhysWokeUp_(sPhysMsg &msg, cMultiParm *pReply);          // miss01.osm 0x10004630
    virtual void OnPhysMadePhysical_(sPhysMsg &msg, cMultiParm *pReply);    // miss01.osm 0x10004650
    virtual void OnPhysMadeNonPhysical_(sPhysMsg &msg, cMultiParm *pReply); // miss01.osm 0x10004670
    virtual void OnPhysCollision_(sPhysMsg &msg, cMultiParm *pReply);       // miss01.osm 0x10004690
    virtual void OnPhysContactCreate_(sPhysMsg &msg, cMultiParm *pReply);   // miss01.osm 0x100046B0
    virtual void OnPhysContactDestroy_(sPhysMsg &msg, cMultiParm *pReply);  // miss01.osm 0x100046D0
    virtual void OnPhysEnter_(sPhysMsg &msg, cMultiParm *pReply);           // miss01.osm 0x100046F0
    virtual void OnPhysExit_(sPhysMsg &msg, cMultiParm *pReply);            // miss01.osm 0x10004710
    virtual void DoAddMsgMaps();

private:
    // miss01.osm 0x100047F0..0x10004970
    void RouteFellAsleep(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteWokeUp(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteMadePhysical(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteMadeNonPhysical(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteCollision(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteContactCreate(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteContactDestroy(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteEnter(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteExit(sScrMsg *pMsg, cMultiParm *pReply);
};

// StdDoor (base Door; constructor miss01.osm 0x100059E0, GetClassName
// 0x10006AF0): the ordinary door. TurnOn/Open open it, TurnOff/Close
// close it, a frob in the world toggles it unless it is locked and shut;
// it follows its lock (NowLocked closes, NowUnlocked opens) and keeps
// its doubles (ScriptParams links "Double") in step (SynchUp). Each
// state change plays the door's StateChange schema (port: step 7, not
// played; logged once).
class cScr_StdDoor : public cScr_Door {
public:
    cScr_StdDoor(const char *pszName, ObjID iHostObjId) : cScr_Door(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "StdDoor"; }

protected:
    virtual void OnMessage_(sScrMsg &msg, cMultiParm *pReply);          // miss01.osm 0x100068D0
    virtual void OnNowLocked_(sScrMsg &msg, cMultiParm *pReply);        // miss01.osm 0x10005ED0
    virtual void OnNowUnlocked_(sScrMsg &msg, cMultiParm *pReply);      // miss01.osm 0x10005F30
    virtual void OnFrobWorldEnd_(sFrobMsg &msg, cMultiParm *pReply);    // miss01.osm 0x10005F90
    virtual void OnDoorOpen_(sDoorMsg &msg, cMultiParm *pReply);        // miss01.osm 0x10006440
    virtual void OnDoorClose_(sDoorMsg &msg, cMultiParm *pReply);       // miss01.osm 0x10006350
    virtual void OnDoorOpening_(sDoorMsg &msg, cMultiParm *pReply);     // miss01.osm 0x100061F0
    virtual void OnDoorClosing_(sDoorMsg &msg, cMultiParm *pReply);     // miss01.osm 0x100062A0
    virtual void OnDoorHalt_(sDoorMsg &msg, cMultiParm *pReply);        // miss01.osm 0x10006140
    // Vtable 0xC8..0xD0, the class's own.
    virtual void PingDoubles();                                          // miss01.osm 0x10005A10
    virtual int TargState(int state);                                    // miss01.osm 0x10005B30
    virtual void StateChangeTags(int action, int prevAction, char *pszTags, int size); // miss01.osm 0x10005B70

    // The schema of the state change (StateChangeTags) on the door:
    // step 7.
    void PlayStateChange(sDoorMsg &msg);
};

// ToggleDoor (base StdDoor; installer miss01.osm 0x10041017): TurnOn
// and TurnOff both toggle the door.
class cScr_ToggleDoor : public cScr_StdDoor {
public:
    cScr_ToggleDoor(const char *pszName, ObjID iHostObjId) : cScr_StdDoor(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "ToggleDoor"; }

protected:
    virtual void OnMessage_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x10006B40
};

// Lock (base RootScript; constructor miss01.osm 0x10007650, GetClassName
// 0x100077D0): an object that has Locked follows TurnOn/Lock (locked)
// and TurnOff/Unlock (unlocked).
class cScr_Lock : public cScr_RootScript {
public:
    cScr_Lock(const char *pszName, ObjID iHostObjId) : cScr_RootScript(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "Lock"; }

protected:
    virtual void OnMessage_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x10007680
};

// CollisionStick (base Physics; constructor miss01.osm 0x1000E3B0, vtable
// 0x1004EF80, GetClassName 0x1000EB60): a projectile (arrow) that sticks
// in what it hits. Subscribed to its collisions; a hit object it can
// attach to (CanAttach set; a texture always, else an Immobile one that is
// no door or moving terrain, with the chance in percent of its own
// scriptTiming, default 100) makes it reply NonPhys (stuck) and starts
// its life span ("Tick" after 30 s, 150 s when the player is culpable
// for it; then gone unless it was rendered that frame, else another 30
// s); any other hit replies Slay. Taken into a container (Contained event
// 2), the timer goes.
class cScr_CollisionStick : public cScr_Physics {
public:
    cScr_CollisionStick(const char *pszName, ObjID iHostObjId) : cScr_Physics(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "CollisionStick"; }

protected:
    virtual void OnBeginScript_(sScrMsg &msg, cMultiParm *pReply);           // miss01.osm 0x1000E750
    virtual void OnEndScript_(sScrMsg &msg, cMultiParm *pReply);             // miss01.osm 0x1000E7A0
    virtual void OnTimer_(sScrTimerMsg &msg, cMultiParm *pReply);            // miss01.osm 0x1000E9A0
    virtual void OnContained_(sContainedScrMsg &msg, cMultiParm *pReply);    // miss01.osm 0x1000EAC0
    virtual void OnPhysCollision_(sPhysMsg &msg, cMultiParm *pReply);        // miss01.osm 0x1000E7F0
    // Vtable 0xD8, 0xDC, the class's own.
    virtual true_bool CanAttachTo(object obj);                               // miss01.osm 0x1000E3E0
    virtual float LifeSpan();                                                // miss01.osm 0x1000E6B0
};

// JAccuse (base RootScript; constructor miss01.osm 0x10017C90, factory
// MakeJAccuse 0x10043C82): slain by the player, or by something the
// player is culpable for, or itself a thing the player is culpable for,
// it posts "J'Accuse" to the player.
class cScr_JAccuse : public cScr_RootScript {
public:
    cScr_JAccuse(const char *pszName, ObjID iHostObjId) : cScr_RootScript(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "JAccuse"; }

protected:
    virtual void OnSlain_(sSlayMsg &msg, cMultiParm *pReply);
};

#endif
