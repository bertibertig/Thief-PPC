// Thief PPC: src\portal\wrfunc.c (Dromed.exe module wrfunc.obj): queries
// on the world rep. The cell of a point: the location's hint first, then
// the BSP tree, each answer checked against the cell's planes. C in the
// original, C++ here for the shared wrdb.h.

#include "wrdb.h"

// 0x0068CEE0: a point on a plane counts as inside.
static const float kPlaneEpsilon = 0.0f;

// Dromed.exe 0x00544F20
float PortalDistPointFromPlane(const PortalPlane *plane, const mxs_vector *point)
{
    return plane->normal.x * point->x + plane->normal.z * point->z + plane->normal.y * point->y +
           plane->plane_constant;
}

// Dromed.exe 0x00544F50
int PortalTestLocationInsidePlane(const PortalPlane *plane, const mxs_vector *point)
{
    return PortalDistPointFromPlane(plane, point) >= kPlaneEpsilon;
}

// Dromed.exe 0x00544F80
int PortalTestInCell(int cell, const mxs_vector *point)
{
    const PortalCell *portalCell = wr_cell[cell];
    int i;

    for (i = 0; i < portalCell->num_planes; ++i) {
        if (!PortalTestLocationInsidePlane(&portalCell->plane_list[i], point))
            return FALSE;
    }
    return TRUE;
}

// Dromed.exe 0x00544E90 (static): down the BSP tree to a leaf, -1 when the
// point is outside the world.
static int CellFromBsp(const mxs_vector *point)
{
    const wrBspNode *node = g_wrBspTree;

    for (;;) {
        const PortalPlane *plane;
        ulong next;
        float distance;

        if (wrBspFlags(node) & WRBSP_LEAF)
            return (int)node->inside_index;
        plane = node->plane;
        distance = plane->normal.x * point->x + plane->normal.z * point->z + plane->normal.y * point->y;
        if (wrBspFlags(node) & WRBSP_REVERSED)
            distance = -distance - plane->plane_constant;
        else
            distance = distance + plane->plane_constant;
        next = distance >= kPlaneEpsilon ? node->inside_index : node->outside_index;
        if (next == WRBSP_INVALID)
            return -1;
        node = &g_wrBspTree[next];
    }
}

// Dromed.exe 0x00544E00
int ComputeCellForLocation(Location *loc)
{
    int cell;

    if (wr_num_cells == 0) {
        loc->cell = -1;
        return -1;
    }
    if (loc->hint != -1 && loc->hint < wr_num_cells && loc->hint >= 0 && PortalTestInCell(loc->hint, &loc->vec)) {
        loc->cell = loc->hint;
        return loc->cell;
    }
    cell = CellFromBsp(&loc->vec);
    loc->hint = (short)cell;
    if (cell != -1 && PortalTestInCell(cell, &loc->vec)) {
        loc->cell = (short)cell;
        return cell;
    }
    loc->cell = -1;
    return -1;
}
