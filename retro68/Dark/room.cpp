// Thief PPC: src\sim\room.cpp (Dromed.exe module room.obj): a room's file
// form, the point test and the watch lists.
//
// File form (re/formats/roomdb.md): object (s32), ID (s16), center (3
// floats), six planes (4 floats each), the portal count (s32) and the
// portals (rportal.cpp), count*count floats of portal distances, the
// watch list count (s32) and per list its size (s32) and objects (s32).

#include "room.h"

#include "roomutil.h"
#include "rooms.h"
#include "rportal.h"

// Dromed.exe 0x004CF480. Each portal is added to the room, then to
// g_pRooms' list at its ID (appended with a new ID when it has none).
// The distances follow the portals; 1.37's AddPortal computes them from
// the centers, the file's values then replace them, so the port only
// reads them.
cRoom::cRoom(RoomReadWrite movefunc)
{
    int nPortals = 0;
    int nLists = 0;
    int size;
    int i;
    int j;

    movefunc(&m_ObjID, 4, 1);
    movefunc(&m_RoomID, 2, 1);
    movefunc(&m_Center, 4, 3);
    for (i = 0; i < 6; ++i)
        movefunc(&m_Planes[i], 4, 4);

    movefunc(&nPortals, 4, 1);
    for (i = 0; i < nPortals; ++i) {
        cRoomPortal *portal = new cRoomPortal(movefunc);

        AddPortal(portal);
        g_pRooms->AddPortal(portal);
    }
    if (nPortals > 0) {
        m_PortalDists.SetSize((uint)(nPortals * nPortals));
        movefunc(&m_PortalDists[0], 4, (size_t)(nPortals * nPortals));
    }

    movefunc(&nLists, 4, 1);
    for (i = 0; i < nLists; ++i) {
        cDynArray<ObjID> *list = new cDynArray<ObjID>;

        size = 0;
        movefunc(&size, 4, 1);
        list->SetSize(size > 0 ? (uint)size : 0);
        for (j = 0; j < size; ++j)
            movefunc(&(*list)[j], 4, 1);
        m_Watch.Append(list);
    }
}

// Dromed.exe 0x004CF770: the portals belong to the room.
cRoom::~cRoom()
{
    uint i;

    for (i = 0; i < m_Portals.Size(); ++i)
        delete m_Portals[i];
    for (i = 0; i < m_Watch.Size(); ++i)
        delete m_Watch[i];
}

// Dromed.exe 0x004CF960: the Read constructor's fields in its order.
void cRoom::Write(RoomReadWrite movefunc)
{
    int nPortals = (int)m_Portals.Size();
    int nLists = (int)m_Watch.Size();
    int size;
    int i;
    int j;

    movefunc(&m_ObjID, 4, 1);
    movefunc(&m_RoomID, 2, 1);
    movefunc(&m_Center, 4, 3);
    for (i = 0; i < 6; ++i)
        movefunc(&m_Planes[i], 4, 4);

    movefunc(&nPortals, 4, 1);
    for (i = 0; i < nPortals; ++i)
        m_Portals[i]->Write(movefunc);
    if (nPortals > 0)
        movefunc(&m_PortalDists[0], 4, (size_t)(nPortals * nPortals));

    movefunc(&nLists, 4, 1);
    for (i = 0; i < nLists; ++i) {
        size = (int)m_Watch[i]->Size();
        movefunc(&size, 4, 1);
        for (j = 0; j < size; ++j)
            movefunc(&(*m_Watch[i])[j], 4, 1);
    }
}

// Dromed.exe 0x004CFC00: the portal's index becomes its place in the
// room. (1.37 also grows the distance table here and fills it from the
// portal centers.)
void cRoom::AddPortal(cRoomPortal *portal)
{
    portal->SetIndex((int)m_Portals.Size());
    m_Portals.Append(portal);
}

// Dromed.exe 0x004CFE70: stops at the first plane the point is outside of.
BOOL cRoom::PointInside(const mxs_vector &pt) const
{
    int i;

    for (i = 0; i < 6; ++i) {
        if (PointPlaneDist(m_Planes[i], pt) > ON_PLANE_EPSILON)
            return FALSE;
    }
    return TRUE;
}

// Dromed.exe 0x004D00E0
const tPlane &cRoom::GetPortalPlane(int i) const
{
    return m_Portals[i]->GetPlane();
}

// Dromed.exe 0x004D0150
cRoom *cRoom::GetPortalFarRoom(int i) const
{
    return m_Portals[i]->GetFarRoom();
}

// Dromed.exe 0x004D01C0
const mxs_vector &cRoom::GetPortalCenter(int i) const
{
    return m_Portals[i]->GetCenter();
}

// Dromed.exe 0x004CFFC0: makes sure the room has a list for the handle.
void cRoom::AddWatch(int handle)
{
    while ((int)m_Watch.Size() <= handle)
        m_Watch.Append(new cDynArray<ObjID>);
    m_Watch[handle]->SetSize(0);
}

void cRoom::AddWatchElem(int handle, ObjID obj)
{
    if (handle < (int)m_Watch.Size())
        m_Watch[handle]->Append(obj);
}

// The element is replaced by the list's last one (1.37: FastDeleteItem).
void cRoom::RemoveWatchElem(int handle, ObjID obj)
{
    cDynArray<ObjID> *list;
    uint i;

    if (handle >= (int)m_Watch.Size())
        return;
    list = m_Watch[handle];
    for (i = 0; i < list->Size(); ++i) {
        if ((*list)[i] == obj) {
            (*list)[i] = (*list)[list->Size() - 1];
            list->SetSize(list->Size() - 1);
            return;
        }
    }
}

void cRoom::ClearWatch(int handle)
{
    if (handle < (int)m_Watch.Size())
        m_Watch[handle]->SetSize(0);
}
