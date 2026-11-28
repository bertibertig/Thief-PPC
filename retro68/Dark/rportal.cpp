// Thief PPC: src\sim\rportal.cpp (Dromed.exe module rportal.obj): a room
// portal's file form and its links to the rooms and the portal on the
// other side.
//
// Port: the move function converts 4-byte elements between the file's
// little-endian and the host's order, so every field goes through it as
// ints or floats (1.37 moves the planes and the center as whole blocks).

#include "rportal.h"

#include "rooms.h"

// Dromed.exe 0x004D6140: ID, index, plane, the edge count and planes,
// far room, near room, center, far portal.
cRoomPortal::cRoomPortal(RoomReadWrite movefunc)
{
    int nEdges = 0;
    int i;

    movefunc(&m_PortalID, 4, 1);
    movefunc(&m_Index, 4, 1);
    movefunc(&m_Plane, 4, 4);
    movefunc(&nEdges, 4, 1);
    m_Edges.SetSize(nEdges > 0 ? (uint)nEdges : 0);
    for (i = 0; i < nEdges; ++i)
        movefunc(&m_Edges[i], 4, 4);
    movefunc(&m_FarRoomID, 4, 1);
    movefunc(&m_NearRoomID, 4, 1);
    movefunc(&m_Center, 4, 3);
    movefunc(&m_FarPortalID, 4, 1);
}

// Dromed.exe 0x004D6250
cRoomPortal::~cRoomPortal()
{
}

// Dromed.exe 0x004D6290: the same fields in the same order.
void cRoomPortal::Write(RoomReadWrite movefunc)
{
    int nEdges = (int)m_Edges.Size();
    int i;

    movefunc(&m_PortalID, 4, 1);
    movefunc(&m_Index, 4, 1);
    movefunc(&m_Plane, 4, 4);
    movefunc(&nEdges, 4, 1);
    for (i = 0; i < nEdges; ++i)
        movefunc(&m_Edges[i], 4, 4);
    movefunc(&m_FarRoomID, 4, 1);
    movefunc(&m_NearRoomID, 4, 1);
    movefunc(&m_Center, 4, 3);
    movefunc(&m_FarPortalID, 4, 1);
}

// Dromed.exe 0x004D6360
cRoom *cRoomPortal::GetFarRoom() const
{
    return g_pRooms->GetRoom(m_FarRoomID);
}

// Dromed.exe 0x004D63C0
cRoom *cRoomPortal::GetNearRoom() const
{
    return g_pRooms->GetRoom(m_NearRoomID);
}

// Dromed.exe 0x004D6420
cRoomPortal *cRoomPortal::GetFarPortal() const
{
    return g_pRooms->GetPortal(m_FarPortalID);
}
