// Thief PPC: src\sim\rooscrpt.cpp (Dromed.exe module rooscrpt.obj): the
// room script message's names and persistence (rooscrpt.h).

#include "rooscrpt.h"

// 0x006CFDA0: enter and exit per object type; 0x006CFD8C the transit.
static const char *const kRoomMsgNames[4][2] = {
    { "PlayerRoomEnter", "PlayerRoomExit" },
    { "RemotePlayerRoomEnter", "RemotePlayerRoomExit" },
    { "CreatureRoomEnter", "CreatureRoomExit" },
    { "ObjectRoomEnter", "ObjectRoomExit" },
};

sRoomMsg::sRoomMsg(ObjID fromObj, ObjID toObj, ObjID moveObj, eObjType type, eTransType trans)
    : FromObjId(fromObj), ToObjId(toObj), MoveObjId(moveObj), ObjType(type), TransitionType(trans)
{
    switch (trans) {
    case kEnter:
        to = toObj;
        message = DupName(kRoomMsgNames[type][0]);
        break;
    case kExit:
        to = fromObj;
        message = DupName(kRoomMsgNames[type][1]);
        break;
    default:
        to = moveObj;
        message = DupName("ObjRoomTransit");
        break;
    }
}

// Dromed.exe 0x004D5EB0: the factory returns the sPersistent part.
static sPersistent *g_PersistFactorysRoomMsg()
{
    return new sRoomMsg;
}

static sPersistReg g_PersistRegsRoomMsg(g_PersistFactorysRoomMsg, "sRoomMsg");

// Dromed.exe 0x004D5F50
const char *sRoomMsg::GetName()
{
    return "sRoomMsg";
}

// Dromed.exe 0x004D5F60
BOOL sRoomMsg::Persistence()
{
    if (!sScrMsg::Persistence() || PersistentVersion(kRoomMsgVer) != kRoomMsgVer)
        return FALSE;
    Persistent(ToObjId);
    Persistent(FromObjId);
    Persistent(MoveObjId);
    Persistent(ObjType);
    Persistent(TransitionType);
    return TRUE;
}
