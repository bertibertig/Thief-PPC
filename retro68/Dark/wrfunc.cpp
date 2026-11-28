// Thief PPC: src\portal\wrfunc.c (Dromed.exe module wrfunc.obj): queries
// on the world rep. The cell of a point: the location's hint first, then
// the BSP tree, each answer checked against the cell's planes; the cells
// a box reaches through portals. C in the original, C++ here for the
// shared wrdb.h.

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

// Dromed.exe 0x005453B0 (portal_crosses_bbox): is the portal partly
// inside the box? The box must straddle the portal's plane and no side of
// the box may have all of the portal's vertices outside it (conservative,
// as the original). voff: the polygon's first entry in vertex_list.
int portal_crosses_bbox(const PortalCell *c, const PortalPolygon *p, int voff, const mxs_vector *mn,
                        const mxs_vector *mx)
{
    const PortalPlane *plane = &c->plane_list[p->planeid];
    float lo, hi;
    int code = 63, i;

    lo = (plane->normal.x < 0 ? mx->x : mn->x) * plane->normal.x +
         (plane->normal.y < 0 ? mx->y : mn->y) * plane->normal.y +
         (plane->normal.z < 0 ? mx->z : mn->z) * plane->normal.z + plane->plane_constant;
    hi = (plane->normal.x < 0 ? mn->x : mx->x) * plane->normal.x +
         (plane->normal.y < 0 ? mn->y : mx->y) * plane->normal.y +
         (plane->normal.z < 0 ? mn->z : mx->z) * plane->normal.z + plane->plane_constant;
    if (lo > 0 || hi < 0)
        return FALSE;
    for (i = 0; i < p->num_vertices; ++i) {
        const mxs_vector *v = &c->vpool[c->vertex_list[voff + i]];

        if (v->x > mn->x)
            code &= ~1;
        if (v->x < mx->x)
            code &= ~2;
        if (v->y > mn->y)
            code &= ~4;
        if (v->y < mx->y)
            code &= ~8;
        if (v->z > mn->z)
            code &= ~16;
        if (v->z < mx->z)
            code &= ~32;
    }
    return code == 0;
}

// Dromed.exe 0x00545570 (PortalCellsInArea): the seed's cell, then
// breadth first every cell behind a portal that crosses the box, at most
// max. A box of no size is just the seed's cell. The original marks the
// cells in their flags while it searches (and collects the portals'
// flags in portal_area_flags, which only the editor reads); the port
// looks the list through instead.
int PortalCellsInArea(int *cells, int max, const mxs_vector *bmin, const mxs_vector *bmax, Location *seed)
{
    int cell = CellFromLoc(seed), count = 1, head, i, k;

    cells[0] = cell;
    if (cell == CELL_INVALID)
        return 0;
    if (bmin->x == bmax->x && bmin->y == bmax->y && bmin->z == bmax->z)
        return 1;
    for (head = 0; head < count && count < max; ++head) {
        const PortalCell *c = wr_cell[cells[head]];
        int first = c->num_polys - c->num_portal_polys, voff = 0;

        for (i = 0; i < first; ++i)
            voff += c->poly_list[i].num_vertices;
        for (i = first; i < c->num_polys && count < max; voff += c->poly_list[i].num_vertices, ++i) {
            const PortalPolygon *p = &c->poly_list[i];
            int dest = p->destination;

            if (dest >= wr_num_cells)
                continue;
            for (k = 0; k < count && cells[k] != dest; ++k)
                ;
            if (k < count || !portal_crosses_bbox(c, p, voff, bmin, bmax))
                continue;
            cells[count++] = dest;
        }
    }
    return count;
}
