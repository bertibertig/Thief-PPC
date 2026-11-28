// Thief PPC: src\sim\roomloop.cpp (Dromed.exe module roomloop.obj): the
// room system's loop client ("Room System"). It creates the room
// database at the application's init, loads and saves the mission's
// ROOM_DB block (version 0.4, which must match exactly), puts the objects
// in their rooms after a load and, at the sim's start, sends the first
// room messages (InitObjRooms). The per-frame room tracking runs from
// the position listener (roomcore.cpp), not from this client's frames.
//
// Left out: the other systems this client drives in 1.37 (each a later
// step): the room EAX (ROOM_EAX 0.1, roomeax.obj, sound), the sound
// propagation (psndapi; its frame update ApplyPropSounds), the AI's room
// database (AI_ROOM_DB 0.5, rpaths.obj, step 6) and the Acoustics,
// Ambient and RoomGrav properties' own init (the port's RoomGrav row is
// in UnportedProps.cpp).
//
// Port: the move function converts the elements between the file's
// little-endian order and the host's (the callers move one field type at
// a time, 2- or 4-byte elements).

#include "roomloop.h"

#include "appagg.h"
#include "dbasemsg.h"
#include "iobjsys.h"
#include "loopapi.h"
#include "loopids.h"
#include "loopmsg.h"
#include "objloop.h"
#include "rooms.h"
#include "roomsys.h"
#include "simman.h"
#include "tagfile.h"
#include "thief_platform.h"

static const TagFileTag kRoomDBTag = { "ROOM_DB" }; // 0x006CF260
static const TagVersion kRoomDBVersion = { 0, 4 };

static ITagFile *gpRoomFile; // 0x007DC420

static void SwapElements(void *buf, size_t elsize, size_t nelem, BOOL toFile)
{
    uchar *p = (uchar *)buf;
    size_t i;

    if (elsize == 4) {
        for (i = 0; i < nelem; ++i, p += 4) {
            if (toFile)
                ThiefWriteLE32(p, *(uint *)p);
            else
                *(uint *)p = ThiefReadLE32(p);
        }
    } else if (elsize == 2) {
        for (i = 0; i < nelem; ++i, p += 2) {
            if (toFile)
                ThiefWriteLE16(p, *(ushort *)p);
            else
                *(ushort *)p = ThiefReadLE16(p);
        }
    }
}

// Dromed.exe 0x004D14C0: a write swaps to the file's order, moves and
// swaps back; a read moves and swaps to the host's.
static void RoomMove(void *buf, size_t elsize, size_t nelem)
{
    if (gpRoomFile->OpenMode() == kTagOpenWrite) {
        SwapElements(buf, elsize, nelem, TRUE);
        gpRoomFile->Move((char *)buf, (int)(elsize * nelem));
        SwapElements(buf, elsize, nelem, FALSE);
        return;
    }
    gpRoomFile->Move((char *)buf, (int)(elsize * nelem));
    SwapElements(buf, elsize, nelem, FALSE);
}

// Dromed.exe 0x004D14E0: TRUE when the block is open with exactly the
// expected version.
static BOOL OpenRoomBlock(ITagFile *file, const TagFileTag *tag, const TagVersion *expected)
{
    TagVersion version = *expected;
    long result;

    gpRoomFile = file;
    result = file->OpenBlock(tag, &version);
    if (version.major == expected->major && version.minor == expected->minor)
        return result == 0;
    file->CloseBlock();
    return FALSE;
}

// Dromed.exe 0x004D1330. A reset empties the database; a load or save of
// the concrete objects reads or writes ROOM_DB (a save only of all
// concrete objects or of the terrain's); after the load (and the
// default database) the objects are put in their rooms.
static void RoomDatabaseMsg(const sDatabaseMsg *msg)
{
    switch (DB_MSG(msg->msg)) {
    case kDatabaseReset:
        ClearRooms();
        break;
    case kDatabaseLoad:
        if (msg->msg & kObjPartConcrete) {
            if (OpenRoomBlock(msg->file, &kRoomDBTag, &kRoomDBVersion)) {
                LoadRooms(RoomMove);
                msg->file->CloseBlock();
            }
        }
        break;
    case kDatabaseSave:
        if ((msg->msg & (kObjPartConcrete | kObjConcreteSubparts)) == kObjPartConcrete ||
            (msg->msg & kObjPartTerrain)) {
            if (OpenRoomBlock(msg->file, &kRoomDBTag, &kRoomDBVersion)) {
                SaveRooms(RoomMove);
                msg->file->CloseBlock();
            }
        }
        break;
    case kDatabaseDefault:
    case kDatabasePostLoad:
        if (msg->msg & kObjPartConcrete)
            PostLoadRooms();
        break;
    }
}

// Dromed.exe 0x004D1200: the sim's start.
static void RoomSimListener(const sDispatchMsg *, const sDispatchListenerDesc *)
{
    InitObjRooms();
}

// 0x006CF2A8
static const sDispatchListenerDesc kRoomSimListenerDesc = { &LOOPID_Room, kSimInit, RoomSimListener, NULL };

// Dromed.exe 0x004D1300
static void RoomListenToSim(void)
{
    ISimManager *simMan = AppGetObj(ISimManager);

    simMan->Listen(&kRoomSimListenerDesc);
    SafeRelease(simMan);
}

// Dromed.exe 0x004D1590: a deleted object leaves its room.
static void RoomObjListener(ObjID obj, eObjNotifyMsg msg, void *)
{
    if (msg == kObjNotifyDelete && g_pRooms != NULL)
        g_pRooms->SetObjRoom(obj, NULL);
}

// Dromed.exe 0x004D1550
static void RoomListenToObjs(void)
{
    sObjListenerDesc desc = { RoomObjListener, NULL };
    IObjectSystem *objSys = AppGetObj(IObjectSystem);

    objSys->Listen(&desc);
    SafeRelease(objSys);
}

// Dromed.exe 0x004D1240
static eLoopMessageResult RoomReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    switch (message) {
    case kMsgEnd:
        delete (tLoopClientData *)context;
        break;
    case kMsgDatabase:
        RoomDatabaseMsg((const sDatabaseMsg *)data);
        break;
    case kMsgAppInit:
        InitRooms();
        RoomListenToObjs();
        RoomListenToSim();
        break;
    case kMsgAppTerm:
        TermRooms();
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x004D1210
static ILoopClient *RoomClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(RoomReceiveMessage, context, desc);
}

// Dromed.exe 0x006CF2B8 (1.37 also takes the frames, for the sound
// propagation).
const sLoopClientDesc RoomLoopClientDesc = {
    &LOOPID_Room,
    "Room System",
    0x4000,
    kMsgEnd | kMsgsFrame | kMsgDatabase | kMsgAppInit | kMsgAppTerm,
    kLCF_Callback,
    { RoomClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainBefore, &LOOPID_SimFinish }, kMsgsFrame },
        { { kConstrainBefore, &LOOPID_DarkSim }, kMsgDatabase },
        { { kConstrainBefore, &LOOPID_Schema }, kMsgAppInit | kMsgAppTerm },
        { { kConstrainAfter, &LOOPID_AI }, kMsgDatabase | kMsgAppInit | kMsgAppTerm },
        { { kConstrainAfter, &LOOPID_ObjSys }, kMsgAppInit | kMsgAppTerm },
    }
};
