// Thief PPC: src\sim\room.h: one room of the room database: its object
// (the room archetype's concrete object the scripts sit on; several rooms
// can share one), its ID (the index in cRooms), the six planes that bound
// it (normals pointing out), its portals, the distances between the
// portals' centers and, per watch, the objects in it the watch wants.
//
// 1.37's cRoom is 0x8A bytes, packed: object +0, short ID +4, center +6,
// planes +0x12, portals +0x72 (cDynArray), portal distances +0x7A
// (cDynArray of cDynArray<float>), watch lists +0x82 (cDynArray of
// cDynArray<ObjID>).
#ifndef ROOM_H
#define ROOM_H

#include "dynarray.h"
#include "roombase.h"

class cRoomPortal;

class cRoom {
public:
    // Reads the room and its portals; each portal also goes into
    // g_pRooms' portal list.
    explicit cRoom(RoomReadWrite movefunc); // Dromed.exe 0x004CF480
    ~cRoom();                               // Dromed.exe 0x004CF770

    void Write(RoomReadWrite movefunc);     // Dromed.exe 0x004CF960

    ObjID GetObjID() const { return m_ObjID; }
    short GetRoomID() const { return m_RoomID; }
    void SetRoomID(short id) { m_RoomID = id; }
    const mxs_vector &GetCenterPt() const { return m_Center; }
    const tPlane &GetPlane(int i) const { return m_Planes[i]; }

    // TRUE when the point is within (or on) all six planes.
    BOOL PointInside(const mxs_vector &pt) const; // Dromed.exe 0x004CFE70

    int GetNumPortals() const { return (int)m_Portals.Size(); }
    cRoomPortal *GetPortal(int i) const { return m_Portals[i]; }
    const tPlane &GetPortalPlane(int i) const;     // Dromed.exe 0x004D00E0
    cRoom *GetPortalFarRoom(int i) const;          // Dromed.exe 0x004D0150
    const mxs_vector &GetPortalCenter(int i) const; // Dromed.exe 0x004D01C0
    float GetPortalDist(int from, int to) const { return m_PortalDists[from * m_Portals.Size() + to]; }

    // Watch lists.
    void AddWatch(int handle);               // Dromed.exe 0x004CFFC0
    int GetNumWatchLists() const { return (int)m_Watch.Size(); }
    void AddWatchElem(int handle, ObjID obj);
    void RemoveWatchElem(int handle, ObjID obj);
    void ClearWatch(int handle);
    int GetWatchSize(int handle) const { return (int)m_Watch[handle]->Size(); }
    ObjID GetWatchElem(int handle, int i) const { return (*m_Watch[handle])[i]; }

private:
    void AddPortal(cRoomPortal *portal);    // Dromed.exe 0x004CFC00

    ObjID m_ObjID;
    short m_RoomID;
    mxs_vector m_Center;
    tPlane m_Planes[6];
    cDynArray<cRoomPortal *> m_Portals;
    // Port: one block of n*n floats instead of n arrays of n.
    cDynArray<float> m_PortalDists;
    cDynArray<cDynArray<ObjID> *> m_Watch;
};

#endif
