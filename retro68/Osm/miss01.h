// Thief PPC: ..\src\miss01.scr's classes (miss01.osm, after gen's 139).
// Reconstructed so far: PartnerPortController. The others wait on their
// engine systems (docs/todo.md, step 3.4).
#ifndef MISS01_H
#define MISS01_H

#include "roomscr.h"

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

#endif
