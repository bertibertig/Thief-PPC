// Thief PPC: src\sim\rooms.cpp (Dromed.exe module rooms.obj): the room
// database (rooms.h), the search for an object's room and the room
// script messages.
//
// The per-frame path: the position listener (roomcore.cpp) calls
// UpdateRoomData for each object that moved. An object with a room is
// followed through that room's portals (its neighbours and theirs), so a
// move costs a few plane tests; only an object without a room is looked
// up in every room (RoomFromPoint). Nothing on this path allocates
// except a room change (the messages' names).
//
// Left out of 1.37 here: the portal/enter/exit/transition callbacks
// (rooms.h), the contained objects that move with their container (1.37
// asks IContainSys; the port has no containment yet), the gravity factor
// a room change applies to the object's physics (FindObjRoom: the
// RoomGrav property, not set in the training; the port's physics has no
// per-object gravity) and the "RoomSpew"/"OutOfRoomSpew" debug output.

#include "rooms.h"

#include "appagg.h"
#include "playrobj.h"
#include "room.h"
#include "rooscrpt.h"
#include "roomutil.h"
#include "rportal.h"
#include "scrptapi.h"
#include "thief_platform.h"
#include "UnportedSim.h"

// The constructor's watch: every object (folded with another function
// that returns 1 in 1.37).
static BOOL TrueFunc(ObjID)
{
    return TRUE;
}

// Dromed.exe 0x004D2620
cRooms::cRooms()
{
    int handle;

    AddWatch(TrueFunc, &handle);
}

// Dromed.exe 0x004D2890
cRooms::~cRooms()
{
    ClearRooms();
}

// Dromed.exe 0x004D2AF0: each room's ID becomes its index; the table
// maps the room's object to it (the last room wins for an object shared
// by several).
void cRooms::Read(RoomReadWrite movefunc)
{
    int count = 0;
    int i;
    int w;

    movefunc(&count, 4, 1);
    for (i = 0; i < count; ++i) {
        cRoom *room = new cRoom(movefunc);

        room->SetRoomID((short)m_Rooms.Size());
        m_ObjRoom.Set(room->GetObjID(), room);
        m_Rooms.Append(room);
        // Port: a room of a file with fewer watch lists than watches gets
        // empty ones (1.37 would fail its range check later).
        for (w = room->GetNumWatchLists(); w < (int)m_Watches.Size(); ++w)
            room->AddWatch(w);
    }
}

// Dromed.exe 0x004D2D20
void cRooms::Write(RoomReadWrite movefunc)
{
    int count = (int)m_Rooms.Size();
    int i;

    movefunc(&count, 4, 1);
    for (i = 0; i < count; ++i)
        m_Rooms[i]->Write(movefunc);
}

// Dromed.exe 0x004D2DB0: the rooms (with their portals), every object's
// room and the portal list; the watches stay.
void cRooms::ClearRooms()
{
    uint i;

    for (i = 0; i < m_Rooms.Size(); ++i)
        delete m_Rooms[i];
    m_Rooms.SetSize(0);
    m_ObjRoom.Clear(10);
    m_Portals.SetSize(0);
}

// The Read constructor's part of cRoom (Dromed.exe 0x004CF480).
void cRooms::AddPortal(cRoomPortal *portal)
{
    int id = portal->GetPortalID();
    uint i;

    if (id < 0) {
        portal->SetPortalID((int)m_Portals.Size());
        m_Portals.Append(portal);
        return;
    }
    if ((uint)id >= m_Portals.Size()) {
        i = m_Portals.Size();
        m_Portals.SetSize((uint)id + 1);
        for (; i < m_Portals.Size(); ++i)
            m_Portals[i] = NULL;
    }
    m_Portals[id] = portal;
}

// Dromed.exe 0x004D2EE0: the first free slot or a new one; every room
// gets an empty list for it.
void cRooms::AddWatch(tWatchCallback callback, int *handle)
{
    uint i;

    for (i = 0; i < m_Watches.Size(); ++i) {
        if (m_Watches[i] == NULL)
            break;
    }
    if (i == m_Watches.Size())
        m_Watches.Append(callback);
    else
        m_Watches[i] = callback;
    *handle = (int)i;
    for (i = 0; i < m_Rooms.Size(); ++i)
        m_Rooms[i]->AddWatch(*handle);
}

// Dromed.exe 0x004D2FF0: the slot is freed and the rooms' lists emptied.
void cRooms::RemoveWatch(int handle)
{
    uint i;

    if (handle < 0 || handle >= (int)m_Watches.Size())
        return;
    m_Watches[handle] = NULL;
    for (i = 0; i < m_Rooms.Size(); ++i)
        m_Rooms[i]->ClearWatch(handle);
}

// Dromed.exe 0x004D4380: only concrete objects. Leaving every room drops
// the object from all the old room's lists; entering one adds it to the
// lists of the watches that want it.
void cRooms::SetObjRoom(ObjID obj, cRoom *room)
{
    cRoom *old;
    uint i;

    if (obj <= 0)
        return;
    if (room == NULL) {
        old = m_ObjRoom.Search(obj);
        if (old != NULL) {
            for (i = 0; i < m_Watches.Size(); ++i)
                old->RemoveWatchElem((int)i, obj);
        }
        m_ObjRoom.Delete(obj);
        return;
    }
    m_ObjRoom.Set(obj, room);
    for (i = 0; i < m_Watches.Size(); ++i) {
        if (m_Watches[i] != NULL && m_Watches[i](obj))
            room->AddWatchElem((int)i, obj);
    }
}

// Dromed.exe 0x004D3CD0. Up to eight rooms may contain the point (more
// is an error and gives none). Of two, the portal between them decides:
// the one with fewer portals looks for its portal to the other, and the
// point's side of that portal's plane picks the room; without such a
// portal there is no room. 1.37 picks the pair once and repeats the same
// decision until one room is left in the count, then returns the first
// candidate still in the list; the port does the decision once, with the
// same result.
cRoom *cRooms::RoomFromPoint(const mxs_vector &pt)
{
    cRoom *found[8];
    int nFound = 0;
    int first;
    int second;
    cRoom *a;
    cRoom *b;
    int i;
    uint r;

    for (r = 0; r < m_Rooms.Size(); ++r) {
        if (m_Rooms[r]->PointInside(pt)) {
            if (nFound == 8)
                return NULL;
            found[nFound++] = m_Rooms[r];
        }
    }
    if (nFound == 0)
        return NULL;
    if (nFound == 1)
        return found[0];

    first = 0;
    second = 1;
    a = found[first];
    b = found[second];
    if (a->GetNumPortals() < b->GetNumPortals()) {
        for (i = 0; i < a->GetNumPortals(); ++i) {
            if (a->GetPortalFarRoom(i) == b)
                break;
        }
        if (i == a->GetNumPortals())
            return NULL;
        // Beyond a's portal: in b.
        if (PointPlaneDist(a->GetPortalPlane(i), pt) > ON_PLANE_EPSILON)
            found[first] = NULL;
        else
            found[second] = NULL;
    } else {
        for (i = 0; i < b->GetNumPortals(); ++i) {
            if (b->GetPortalFarRoom(i) == a)
                break;
        }
        if (i == b->GetNumPortals())
            return NULL;
        // On b's side of its portal: in b.
        if (PointPlaneDist(b->GetPortalPlane(i), pt) <= ON_PLANE_EPSILON)
            found[first] = NULL;
        else
            found[second] = NULL;
    }
    for (i = 0; i < nFound; ++i) {
        if (found[i] != NULL)
            return found[i];
    }
    return NULL;
}

// Dromed.exe 0x004D40B0. No room for the point: the object is in none
// (and no exit message is sent). A new room: the object leaves the old
// room's watch lists and SetObjRoom puts it in the new one's.
BOOL cRooms::FindObjRoom(ObjID obj, const mxs_vector &pt)
{
    cRoom *old = m_ObjRoom.Search(obj);
    cRoom *room = RoomFromPoint(pt);
    uint i;

    if (room == NULL) {
        SetObjRoom(obj, NULL);
        return FALSE;
    }
    if (room != old) {
        for (i = 0; i < m_Watches.Size(); ++i) {
            if (m_Watches[i] != NULL && m_Watches[i](obj) && old != NULL)
                old->RemoveWatchElem((int)i, obj);
        }
        SetObjRoom(obj, room);
        // 1.37: an object with physics gets its gravity times the new
        // room's RoomGrav (left out, see the top).
    }
    return TRUE;
}

// Dromed.exe 0x004D3410. An object without a room is looked up (an
// object that finds one gets no enter message). Otherwise the search
// goes, in this order, to the neighbour behind the first portal the point
// is beyond and that contains it; then, if the point has left the room,
// to a neighbour that contains it, or a neighbour's neighbour (two
// transitions). When none does the object is in no room.
void cRooms::UpdateRoomData(ObjID obj, const mxs_vector &pt)
{
    cRoom *room = m_ObjRoom.Search(obj);
    cRoom *next = NULL;
    cRoom *next2 = NULL;
    cRoom *cand;
    BOOL found = FALSE;
    int i;
    int j;

    if (room == NULL) {
        FindObjRoom(obj, pt);
        return;
    }
    for (i = 0; i < room->GetNumPortals() && !found; ++i) {
        if (PointPlaneDist(room->GetPortalPlane(i), pt) > ON_PLANE_EPSILON) {
            cand = room->GetPortalFarRoom(i);
            if (cand->PointInside(pt)) {
                next = cand;
                found = TRUE;
            }
        }
    }
    if (!found) {
        if (room->PointInside(pt))
            return;
        for (i = 0; i < room->GetNumPortals() && !found; ++i) {
            cand = room->GetPortalFarRoom(i);
            if (cand->PointInside(pt)) {
                next = cand;
                found = TRUE;
                break;
            }
            for (j = 0; j < cand->GetNumPortals(); ++j) {
                cRoom *far = cand->GetPortalFarRoom(j);

                if (far != room && far->PointInside(pt)) {
                    next = cand;
                    next2 = far;
                    found = TRUE;
                    break;
                }
            }
        }
    }
    if (!found) {
        SetObjRoom(obj, NULL);
        return;
    }
    UpdateObjRoom(obj, room, next);
    if (next2 != NULL)
        UpdateObjRoom(obj, next, next2);
}

// Dromed.exe 0x004D3890: the watch lists follow the object, then, when
// the room object changes, the room messages go out; the table is set
// last.
void cRooms::UpdateObjRoom(ObjID obj, cRoom *roomFrom, cRoom *roomTo)
{
    ObjID fromObj = roomFrom->GetObjID();
    ObjID toObj = roomTo->GetObjID();
    int handle;
    int i;

    for (handle = 0; handle < (int)m_Watches.Size(); ++handle) {
        if (m_Watches[handle] == NULL || !m_Watches[handle](obj))
            continue;
        for (i = 0; i < roomFrom->GetWatchSize(handle); ++i) {
            if (roomFrom->GetWatchElem(handle, i) == obj) {
                roomFrom->RemoveWatchElem(handle, obj);
                roomTo->AddWatchElem(handle, obj);
                break;
            }
        }
    }
    // Port: one line per player room change (1.37: "%s going from %s
    // (%d) to %s (%d)" for every object under the RoomSpew config).
    if (obj == gPlayerObj)
        ThiefLog("room: player %d -> %d (obj %d -> %d)", roomFrom->GetRoomID(), roomTo->GetRoomID(), fromObj, toObj);
    if (fromObj != toObj)
        SendRoomMessages(fromObj, toObj, obj);
    m_ObjRoom.Set(obj, roomTo);
}

// Dromed.exe 0x004D3150: the player, an AI (creature) or an object. The
// three messages always go out, also to a room object 0 (the first room
// of InitObjRooms).
void SendRoomMessages(ObjID fromObj, ObjID toObj, ObjID moveObj)
{
    sRoomMsg::eObjType type;
    IScriptMan *scriptMan;

    if (gPlayerObj != 0 && moveObj == gPlayerObj)
        type = sRoomMsg::kPlayer;
    else
        type = StandInObjIsAI(moveObj) ? sRoomMsg::kCreature : sRoomMsg::kObject;

    scriptMan = AppGetObj(IScriptMan);
    {
        sRoomMsg exitMsg(fromObj, toObj, moveObj, type, sRoomMsg::kExit);
        scriptMan->SendMessage(&exitMsg, NULL);
    }
    {
        sRoomMsg enterMsg(fromObj, toObj, moveObj, type, sRoomMsg::kEnter);
        scriptMan->SendMessage(&enterMsg, NULL);
    }
    {
        sRoomMsg transitMsg(fromObj, toObj, moveObj, type, sRoomMsg::kRoomTransit);
        scriptMan->SendMessage(&transitMsg, NULL);
    }
    SafeRelease(scriptMan);
}
