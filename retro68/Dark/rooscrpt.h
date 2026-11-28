// Thief PPC: src\sim\rooscrpt.h: the room script message (sRoomMsg) the
// room system sends when an object goes from one room object to another
// (rooms.cpp SendRoomMessages): an exit message to the room left, an
// enter message to the room entered, "ObjRoomTransit" to the object.
//
// 1.37's sRoomMsg is 0x4C bytes: the sScrMsg (0x38), from room object
// +0x38, to room object +0x3C, moving object +0x40, object type +0x44,
// transition +0x48. Persistence (Dromed.exe 0x004D5F60): the sScrMsg's
// fields, int version 1, then to, from, move, type, transition.
#ifndef ROOSCRPT_H
#define ROOSCRPT_H

#include "scrptmsg.h"

#define kRoomMsgVer 1

struct sRoomMsg : public sScrMsg {
    enum eObjType { kPlayer, kRemotePlayer, kCreature, kObject, kNull };
    enum eTransType { kEnter, kExit, kRoomTransit };

    // Dromed.exe 0x004D5EB0 (the factory's constructor): type kNull.
    sRoomMsg() : FromObjId(0), ToObjId(0), MoveObjId(0), ObjType(kNull), TransitionType(kEnter) {}
    // The message goes to the room entered, the room left or the moving
    // object, named after the object type and the transition (1.37: the
    // constructor inlined into SendRoomMessages, the names at 0x006CFDA0).
    sRoomMsg(ObjID fromObj, ObjID toObj, ObjID moveObj, eObjType type, eTransType trans);

    PERSIST_DECLARE_PERSISTENT();

    ObjID FromObjId;
    ObjID ToObjId;
    ObjID MoveObjId;
    int ObjType;
    int TransitionType;
};

#endif
