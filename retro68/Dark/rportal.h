// Thief PPC: src\sim\rportal.h: a room portal, the plane a room shares
// with one neighbour (its far room), the edge planes that bound the
// opening, and the portal on the other side.
//
// 1.37's cRoomPortal is 0x38 bytes: ID +0, index +4, plane +8, edge
// planes +0x18 (cDynArray<tPlane>), far room ID +0x20, near room ID
// +0x24, center +0x28, far portal ID +0x34.
#ifndef RPORTAL_H
#define RPORTAL_H

#include "dynarray.h"
#include "roombase.h"

class cRoomPortal {
public:
    // Reads the portal (the room's Read constructor, room.cpp).
    explicit cRoomPortal(RoomReadWrite movefunc); // Dromed.exe 0x004D6140
    ~cRoomPortal(); // Dromed.exe 0x004D6250

    void Write(RoomReadWrite movefunc); // Dromed.exe 0x004D6290

    cRoom *GetFarRoom() const;          // Dromed.exe 0x004D6360
    cRoom *GetNearRoom() const;         // Dromed.exe 0x004D63C0
    cRoomPortal *GetFarPortal() const;  // Dromed.exe 0x004D6420

    int GetPortalID() const { return m_PortalID; }
    void SetPortalID(int id) { m_PortalID = id; }
    int GetIndex() const { return m_Index; }
    void SetIndex(int index) { m_Index = index; }
    const tPlane &GetPlane() const { return m_Plane; }
    int GetNumEdges() const { return (int)m_Edges.Size(); }
    const tPlane &GetEdgePlane(int i) const { return m_Edges[i]; }
    int GetFarRoomID() const { return m_FarRoomID; }
    int GetNearRoomID() const { return m_NearRoomID; }
    const mxs_vector &GetCenter() const { return m_Center; }

private:
    int m_PortalID;
    int m_Index;
    tPlane m_Plane;
    cDynArray<tPlane> m_Edges;
    int m_FarRoomID;
    int m_NearRoomID;
    mxs_vector m_Center;
    int m_FarPortalID;
};

#endif
