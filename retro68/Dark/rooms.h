// Thief PPC: src\sim\rooms.h: the room database (cRooms, g_pRooms): the
// rooms, the portals by ID, which room each object is in, and the
// watches (callbacks that pick the objects a room keeps a list of).
//
// 1.37's cRooms is 0x90 bytes: rooms +0 (cDynArray<cRoom*>), the object
// table +8 (cHashTable<ObjID, cRoom*>), portals +0x24, the portal, enter
// and exit callback tables +0x2C/+0x48/+0x64, transition callbacks +0x80,
// watch callbacks +0x88. Port: the callback tables are left out; nothing
// in the port registers one (in 1.37: the AI's room database and the
// sound propagation, neither reconstructed).
#ifndef ROOMS_H
#define ROOMS_H

#include "dynarray.h"
#include "hashpp.h"
#include "roombase.h"

class cRooms {
public:
    cRooms();  // Dromed.exe 0x004D2620
    ~cRooms(); // Dromed.exe 0x004D2890

    void Read(RoomReadWrite movefunc);  // Dromed.exe 0x004D2AF0
    void Write(RoomReadWrite movefunc); // Dromed.exe 0x004D2D20
    void ClearRooms();                  // Dromed.exe 0x004D2DB0

    int GetNumRooms() const { return (int)m_Rooms.Size(); }
    cRoom *GetRoom(int id) const { return (id >= 0 && id < (int)m_Rooms.Size()) ? m_Rooms[id] : NULL; }
    int GetNumPortals() const { return (int)m_Portals.Size(); }
    cRoomPortal *GetPortal(int id) const
    {
        return (id >= 0 && id < (int)m_Portals.Size()) ? m_Portals[id] : NULL;
    }
    // At the portal's ID; one without (negative) gets the next free ID.
    void AddPortal(cRoomPortal *portal);

    // The room the object is in, NULL when none.
    cRoom *GetObjRoom(ObjID obj) const { return m_ObjRoom.Search(obj); }
    void SetObjRoom(ObjID obj, cRoom *room); // Dromed.exe 0x004D4380

    // The room that contains the point; when two do (the point is on
    // their shared portal), the one the point is on the inner side of.
    cRoom *RoomFromPoint(const mxs_vector &pt);          // Dromed.exe 0x004D3CD0
    // Looks the object's room up from scratch; FALSE when no room
    // contains the point (the object is then in none).
    BOOL FindObjRoom(ObjID obj, const mxs_vector &pt);   // Dromed.exe 0x004D40B0
    // After a move: follows the object through the portals of its room
    // and sends the room messages.
    void UpdateRoomData(ObjID obj, const mxs_vector &pt); // Dromed.exe 0x004D3410

    void AddWatch(tWatchCallback callback, int *handle); // Dromed.exe 0x004D2EE0
    void RemoveWatch(int handle);                        // Dromed.exe 0x004D2FF0
    int GetNumWatches() const { return (int)m_Watches.Size(); }

private:
    void UpdateObjRoom(ObjID obj, cRoom *roomFrom, cRoom *roomTo); // Dromed.exe 0x004D3890

    cDynArray<cRoom *> m_Rooms;
    cHashTable<ObjID, cRoom *> m_ObjRoom;
    cDynArray<cRoomPortal *> m_Portals;
    cDynArray<tWatchCallback> m_Watches;
};

// The room database (roomcore.cpp; Dromed.exe 0x007DC40C).
extern cRooms *g_pRooms;

// The exit message to the room object left, the enter message to the one
// entered and "ObjRoomTransit" to the object (rooscrpt.h).
void SendRoomMessages(ObjID fromObj, ObjID toObj, ObjID moveObj); // Dromed.exe 0x004D3150

#endif
