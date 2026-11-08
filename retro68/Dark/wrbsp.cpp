// Thief PPC: src\portal wrbsp.cpp (Dromed.exe module wrbsp.obj), the read
// side: the BSP tree over the cells that finds the cell of a point
// (wrfunc.cpp). The editor parts (building, splitting, writing the tree)
// are not here.
//
// The tree and the extra-plane list are cDynArrays in the original
// (wrBspTree, gExtraPlaneList); plain arrays here.

#include "wrdb.h"

wrBspNode *g_wrBspTree;
int g_wrBspTreeSize;

static PortalPlane **s_ExtraPlanes;
static uint s_nExtraPlanes;
static uint s_nExtraPlanesRoom;

// Dromed.exe 0x0045B320
PortalPlane *AddExtraPlane(mxs_vector normal, float constant)
{
    PortalPlane *plane = new PortalPlane;

    plane->normal = normal;
    plane->plane_constant = constant;
    if (s_nExtraPlanes == s_nExtraPlanesRoom) {
        s_nExtraPlanesRoom = s_nExtraPlanesRoom ? s_nExtraPlanesRoom * 2 : 64;
        s_ExtraPlanes = (PortalPlane **)realloc(s_ExtraPlanes, s_nExtraPlanesRoom * sizeof(PortalPlane *));
    }
    s_ExtraPlanes[s_nExtraPlanes++] = plane;
    return plane;
}

// Dromed.exe 0x0045B230
void ClearExtraPlanes(void)
{
    uint i;

    for (i = 0; i < s_nExtraPlanes; ++i)
        delete s_ExtraPlanes[i];
    free(s_ExtraPlanes);
    s_ExtraPlanes = NULL;
    s_nExtraPlanes = s_nExtraPlanesRoom = 0;
}

// Dromed.exe 0x0045C3D0: the extra planes (planes no cell has), then the
// nodes: parent word, the plane as (cell, plane index) or (-1, extra
// plane index), inside and outside child (a leaf's inside is its cell).
void wrBspTreeRead(ulong (*readU32)(void), float (*readFloat)(void))
{
    int count, i;

    count = (int)readU32();
    for (i = 0; i < count; ++i) {
        mxs_vector normal;
        float constant;

        normal.x = readFloat();
        normal.y = readFloat();
        normal.z = readFloat();
        constant = readFloat();
        AddExtraPlane(normal, constant);
    }
    wrBspTreeDeallocate();
    g_wrBspTreeSize = (int)readU32();
    if (g_wrBspTreeSize < 1)
        return;
    g_wrBspTree = (wrBspNode *)malloc(g_wrBspTreeSize * sizeof(wrBspNode));
    for (i = 0; i < g_wrBspTreeSize; ++i) {
        wrBspNode *node = &g_wrBspTree[i];
        long cell, plane;

        node->parent_index = readU32();
        cell = (long)readU32();
        plane = (long)readU32();
        if (cell == -1) {
            if (plane == -1) {
                node->plane = NULL;
            } else {
                if ((ulong)plane >= s_nExtraPlanes)
                    CriticalMsg1(LogFmt("Index %d out of range", (int)plane));
                node->plane = s_ExtraPlanes[plane];
            }
        } else {
            node->plane = &wr_cell[cell]->plane_list[plane];
        }
        node->inside_index = readU32();
        node->outside_index = readU32();
    }
}

// Dromed.exe 0x0045B840: every leaf's cell learns its leaf.
void wrBspTreeRefCells(uint index)
{
    while (index != WRBSP_INVALID && g_wrBspTreeSize != 0) {
        wrBspNode *node;

        if (index >= (uint)g_wrBspTreeSize)
            CriticalMsg1(LogFmt("Index %d out of range", (int)index));
        node = &g_wrBspTree[index];
        if (wrBspFlags(node) & WRBSP_LEAF) {
            if (node->inside_index != (ulong)-1)
                wr_cell[node->inside_index]->leaf = index;
            return;
        }
        wrBspTreeRefCells(node->inside_index);
        index = node->outside_index;
    }
}

// Dromed.exe 0x0045BA70
void wrBspTreeDeallocate(void)
{
    free(g_wrBspTree);
    g_wrBspTree = NULL;
    g_wrBspTreeSize = 0;
}

// Dromed.exe 0x0045B790: the leaf that holds the cell.
uint wrBspFindLeaf(int cell)
{
    int i;

    for (i = 0; i < g_wrBspTreeSize; ++i) {
        if ((wrBspFlags(&g_wrBspTree[i]) & WRBSP_LEAF) && g_wrBspTree[i].inside_index == (ulong)cell)
            return (uint)i;
    }
    return WRBSP_INVALID;
}
