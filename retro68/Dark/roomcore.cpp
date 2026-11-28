// Thief PPC: src\sim\roomcore.cpp (Dromed.exe module roomcore.obj): the
// room database's life cycle (roomsys.h) and the position listener that
// keeps each object's room current.
//
// Left out: the editor's room commands (rooms_spew and the others
// InitRooms registers), SpewRooms, DrawRoom, SpewRoomObj.

#include "roomsys.h"

#include "objpos.h"
#include "property.h"
#include "room.h"
#include "rooms.h"
#include "thief_platform.h"

cRooms *g_pRooms; // 0x007DC40C
BOOL g_RoomsOK;   // 0x007DC4F0

// Dromed.exe 0x004D03D0: each object whose position changed (once per
// frame, ObjPosSynchronize).
static void RoomObjPosCallback(ObjID obj, const Position *pos, void *data)
{
    mxs_vector pt = pos->loc.vec;

    ((cRooms *)data)->UpdateRoomData(obj, pt);
}

// Dromed.exe 0x004D0360
void InitRooms(void)
{
    if (g_pRooms != NULL)
        ThiefLog("rooms: InitRooms twice");
    g_pRooms = new cRooms;
    ObjPosListen(RoomObjPosCallback, g_pRooms);
    g_RoomsOK = FALSE;
}

// Dromed.exe 0x004D0410. (The position listener stays registered, as in
// 1.37; the application ends after this.)
void TermRooms(void)
{
    delete g_pRooms;
    g_pRooms = NULL;
}

// Dromed.exe 0x004D0460
void ClearRooms(void)
{
    if (g_pRooms != NULL)
        g_pRooms->ClearRooms();
    g_RoomsOK = FALSE;
}

// Dromed.exe 0x004D0480: a flag, then the rooms when it is set.
void LoadRooms(RoomReadWrite movefunc)
{
    movefunc(&g_RoomsOK, 4, 1);
    if (g_RoomsOK && g_pRooms != NULL) {
        g_pRooms->Read(movefunc);
        // Port: once per mission load.
        ThiefLog("rooms: %d rooms, %d portals", g_pRooms->GetNumRooms(), g_pRooms->GetNumPortals());
    }
    g_RoomsOK = TRUE;
}

// Dromed.exe 0x004D0760
void SaveRooms(RoomReadWrite movefunc)
{
    movefunc(&g_RoomsOK, 4, 1);
    if (g_RoomsOK && g_pRooms != NULL)
        g_pRooms->Write(movefunc);
}

// Calls func for each concrete object of the "Position" property with its
// location (1.37: the property's typed iteration with values).
static void ForEachPositionedObj(void (*func)(ObjID obj, const mxs_vector &pt))
{
    IProperty *prop = GetPropertyNamed("Position");
    sPropertyObjIter iter;
    ObjID obj;
    Position *pos;

    if (prop == NULL)
        return;
    prop->IterStart(&iter);
    while (prop->IterNext(&iter, &obj)) {
        if (obj <= 0)
            continue;
        pos = ObjPosGet(obj);
        if (pos != NULL)
            func(obj, pos->loc.vec);
    }
    prop->IterStop(&iter);
    SafeRelease(prop);
}

static void PostLoadObj(ObjID obj, const mxs_vector &pt)
{
    g_pRooms->FindObjRoom(obj, pt);
}

// Dromed.exe 0x004D04C0: the watch lists are rebuilt from the objects.
// 1.37 empties the lists of its watches (two: every object and the sound
// propagation's); the port empties every list a room has, so a list
// without a watch (the sound's, read from the file) does not keep stale
// objects.
void PostLoadRooms(void)
{
    int r;
    int w;

    if (g_pRooms == NULL)
        return;
    for (r = 0; r < g_pRooms->GetNumRooms(); ++r) {
        cRoom *room = g_pRooms->GetRoom(r);

        for (w = 0; w < room->GetNumWatchLists(); ++w)
            room->ClearWatch(w);
    }
    ForEachPositionedObj(PostLoadObj);
}

static void InitObj(ObjID obj, const mxs_vector &pt)
{
    cRoom *room;

    g_pRooms->FindObjRoom(obj, pt);
    room = g_pRooms->GetObjRoom(obj);
    if (room != NULL)
        SendRoomMessages(0, room->GetObjID(), obj);
}

// Dromed.exe 0x004D0640
void InitObjRooms(void)
{
    if (g_pRooms != NULL)
        ForEachPositionedObj(InitObj);
}
