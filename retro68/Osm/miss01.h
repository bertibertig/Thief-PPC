// Thief PPC: ..\src\miss01.scr's classes (miss01.osm, after gen's 139).
// Reconstructed so far: DoorLocker, PartnerPortController, Reporter,
// RoomReporter. The others wait on their engine systems (docs/todo.md,
// step 3.4).
#ifndef MISS01_H
#define MISS01_H

#include "roomscr.h"

// DoorLocker (base Room; installer miss01.osm 0x10045FD9, factory
// 0x10046002, constructor 0x10028570, vtable 0x10054220): when the player
// enters the room, the door its ControlDevice link points to is locked
// (Locked TRUE, TurnOff to the door) and, if it has a key lock, its key's
// regions are cleared (KeyDst.RegionMask 0). Without the link it prints a
// warning.
class cScr_DoorLocker : public cScr_Room {
public:
    cScr_DoorLocker(const char *pszName, ObjID iHostObjId) : cScr_Room(pszName, iHostObjId) {}

    // miss01.osm 0x100287D0
    virtual const char *GetClassName() { return "DoorLocker"; }

protected:
    virtual void OnPlayerRoomEnter_(sRoomMsg &msg, cMultiParm *pReply); // miss01.osm 0x100285A0
};

// PartnerPortController (base Room; installer miss01.osm 0x10046211,
// factory 0x1004623A, constructor 0x10029480, vtable 0x100545F8): the
// room around the sparring partner's portcullis. After "CloseNow" it
// sends "TurnOff" to the object PartnerPortcullis as soon as the player
// is not in the room (at once when the player is out already).
class cScr_PartnerPortController : public cScr_Room {
public:
    cScr_PartnerPortController(const char *pszName, ObjID iHostObjId) : cScr_Room(pszName, iHostObjId) {}

    // miss01.osm 0x100297D0
    virtual const char *GetClassName() { return "PartnerPortController"; }

protected:
    virtual void OnMessage_(sScrMsg &msg, cMultiParm *pReply);              // miss01.osm 0x10029670
    virtual void OnSim_(sSimMsg &msg, cMultiParm *pReply);                  // miss01.osm 0x100295D0
    virtual void OnPlayerRoomEnter_(sRoomMsg &msg, cMultiParm *pReply);     // miss01.osm 0x100296F0
    virtual void OnPlayerRoomExit_(sRoomMsg &msg, cMultiParm *pReply);      // miss01.osm 0x10029760
    // Vtable 0xD8, the class's own.
    virtual void Update();                                                  // miss01.osm 0x100294B0
};

// Reporter (base RootScript; installer miss01.osm 0x1004629F, factory
// 0x100462C8, constructor 0x100297F0, vtable 0x100546D8): an object of a
// training station that reports being frobbed in the world or selected
// to its coordinator: "ScrFrobWorldEnd" and "ScrWorldSelect" posted to
// the object its ScriptParams link with the data "Coordinator" points to.
class cScr_Reporter : public cScr_RootScript {
public:
    cScr_Reporter(const char *pszName, ObjID iHostObjId) : cScr_RootScript(pszName, iHostObjId) {}

    // miss01.osm 0x10029A70
    virtual const char *GetClassName() { return "Reporter"; }

protected:
    virtual void OnFrobWorldEnd_(sFrobMsg &msg, cMultiParm *pReply); // miss01.osm 0x10029950
    virtual void OnWorldSelect_(sScrMsg &msg, cMultiParm *pReply);   // miss01.osm 0x100299E0
    // Vtable 0xB4, the class's own.
    virtual object GetCoordinator();                                 // miss01.osm 0x10029820
};

// RoomReporter (base Room; installer miss01.osm 0x100463BB, factory
// 0x100463E4, constructor 0x10029CA0, vtable 0x10054880): a station's
// room that reports the player's coming and going to its coordinator:
// "PlayerRoomEnter" and "PlayerRoomExit" posted to the object its
// ScriptParams link with the data "Coordinator" points to.
class cScr_RoomReporter : public cScr_Room {
public:
    cScr_RoomReporter(const char *pszName, ObjID iHostObjId) : cScr_Room(pszName, iHostObjId) {}

    // miss01.osm 0x10029F20
    virtual const char *GetClassName() { return "RoomReporter"; }

protected:
    virtual void OnPlayerRoomEnter_(sRoomMsg &msg, cMultiParm *pReply); // miss01.osm 0x10029E00
    virtual void OnPlayerRoomExit_(sRoomMsg &msg, cMultiParm *pReply);  // miss01.osm 0x10029E90
    // Vtable 0xD8, the class's own.
    virtual object GetCoordinator();                                    // miss01.osm 0x10029CD0
};

#endif

