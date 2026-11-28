// Thief PPC: ..\src\miss01.scr's classes (miss01.osm, after gen's 139).
// Reconstructed so far: TrainingTest, IntroTest, DoorLocker,
// PartnerPortController, Reporter, RoomReporter, DoorReporter. The others
// wait on their engine systems (docs/todo.md, step 3.4).
#ifndef MISS01_H
#define MISS01_H

#include "gen.h"
#include "roomscr.h"
#include "scrpttyp.h"
#include "simscrm.h"

// TrainingTest (base RootScript; factory miss01.osm 0x10045694,
// constructor 0x100217A0, GetClassName 0x10022510): a test of the training. Its "State" data
// goes 0 (waiting, set at the sim's start), 1 (running, once
// CheckForStart accepts a message), 2 (passed, once CheckForSuccess
// does; CheckForFailure calls Failure while it runs). A passed test
// unlocks the next one (its ScriptParams link "Preceeds"). A locked test
// (Locked) ignores its messages. The checks, Start, Success and Failure
// are the subclasses'.
class cScr_TrainingTest : public cScr_RootScript {
public:
    cScr_TrainingTest(const char *pszName, ObjID iHostObjId) : cScr_RootScript(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "TrainingTest"; }

protected:
    virtual void OnMessage_(sScrMsg &msg, cMultiParm *pReply);     // miss01.osm 0x10021EF0
    virtual void OnSim_(sSimMsg &msg, cMultiParm *pReply);         // miss01.osm 0x10021E80
    // Vtable 0xB4..0xD4, the class's own (0xB8 DisplayKeymapping,
    // 0x10021870, is left out: none of the reconstructed tests uses it).
    virtual void VoiceOver(const cScrStr &line);                   // miss01.osm 0x100217D0
    virtual true_bool CheckForStart(const cScrStr &msg, const cMultiParm &data, object from);   // 0x10021BE0
    virtual true_bool CheckForSuccess(const cScrStr &msg, const cMultiParm &data, object from); // 0x10021C20
    virtual true_bool CheckForFailure(const cScrStr &msg, const cMultiParm &data, object from); // 0x10021C60
    virtual void Start();                                          // miss01.osm 0x10021CA0
    virtual void Success();                                        // miss01.osm 0x10021CC0
    virtual void Failure();                                        // miss01.osm 0x10021CE0
    virtual object GetNextTest();                                  // miss01.osm 0x10021D00
};

// IntroTest (base TrainingTest; factory miss01.osm 0x100457B0,
// constructor 0x10024110, GetClassName 0x100243A0): the training's first
// test, in the start room. It starts with the sim (SimStart to itself),
// greets the player (voice overs INTRO_GREET, INTRO_GENERAL) and 12 s
// later opens the start room's door (TurnOn to IntroDoor).
class cScr_IntroTest : public cScr_TrainingTest {
public:
    cScr_IntroTest(const char *pszName, ObjID iHostObjId) : cScr_TrainingTest(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "IntroTest"; }

protected:
    virtual void OnSim_(sSimMsg &msg, cMultiParm *pReply);          // miss01.osm 0x10024260
    virtual void OnTimer_(sScrTimerMsg &msg, cMultiParm *pReply);   // miss01.osm 0x100242F0
    virtual true_bool CheckForStart(const cScrStr &msg, const cMultiParm &data, object from); // 0x10024140
    virtual void Start();                                           // miss01.osm 0x100241D0
};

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

// DoorReporter (base StdDoor; installer miss01.osm 0x10046449, factory
// 0x10046472, constructor 0x10029F40, GetClassName 0x1002A1C0): a
// station's door that, as it starts to open, flushes the voice overs
// (Flush to VOManager) and posts "DoorOpen" to its coordinator (its
// ScriptParams link "Coordinator").
class cScr_DoorReporter : public cScr_StdDoor {
public:
    cScr_DoorReporter(const char *pszName, ObjID iHostObjId) : cScr_StdDoor(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "DoorReporter"; }

protected:
    virtual void OnDoorOpening_(sDoorMsg &msg, cMultiParm *pReply); // miss01.osm 0x1002A130
    // Vtable 0xD4, 0xD8, the class's own.
    virtual object GetCoordinator();                                // miss01.osm 0x10029F70
    virtual void VoiceFlush();                                      // miss01.osm 0x1002A0A0
};

// PhysReporter (base Physics; installer miss01.osm 0x100464D7, factory
// 0x10046500, constructor 0x1002A1E0, GetClassName 0x1002A500): a
// station's object that reports being touched to its coordinator (its
// ScriptParams link "Coordinator"): subscribed to its contacts, it posts
// "PhysContactCreate" for each contact made and "PokeStim" for a poke
// stimulus (act/react, not ported yet).
class cScr_PhysReporter : public cScr_Physics {
public:
    cScr_PhysReporter(const char *pszName, ObjID iHostObjId) : cScr_Physics(pszName, iHostObjId) {}

    virtual const char *GetClassName() { return "PhysReporter"; }

protected:
    virtual void OnBeginScript_(sScrMsg &msg, cMultiParm *pReply);        // miss01.osm 0x1002A340
    virtual void OnPhysContactCreate_(sPhysMsg &msg, cMultiParm *pReply); // miss01.osm 0x1002A390
    virtual void DoAddMsgMaps();                                          // miss01.osm 0x1002A4A0
    // Vtable 0xD8, 0xDC, the class's own.
    virtual object GetCoordinator();                                      // miss01.osm 0x1002A210
    virtual void OnPokeStimStimulus_(sStimMsg &msg, cMultiParm *pReply);  // miss01.osm 0x1002A420

private:
    void RoutePokeStimStimulus(sScrMsg *pMsg, cMultiParm *pReply);
};

#endif

