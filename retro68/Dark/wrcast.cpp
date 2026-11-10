// Thief PPC: rays through the world rep (portal\wrcast.c).
//
// PortalRaycast (Dromed.exe 0x00546090) follows a segment from cell to
// cell: in each cell it finds the plane the ray leaves through and, with
// the convex hull tests (_PortalConvexHull* 0x005458F0..), whether the
// exit point lies in one of that plane's portals; then it goes on in the
// portal's cell, else the ray has hit a wall. This is the same walk with
// the port's own hull test (the exit point against each portal edge, in
// 3D) and without the original's hit location and epsilon handling;
// rendobj.cpp uses it for the objects' shadows (location_sees_light).

#include "wrdb.h"

#include <math.h>

#define RAY_EPSILON 0.001f
#define MAX_STEPS 256

// Is point (on the polygon's plane) inside the convex polygon?
static int InPolygon(const PortalCell *r, const PortalPolygon *p, int voff, const mxs_vector *n,
                     const mxs_vector *point)
{
    int i, sign = 0;

    for (i = 0; i < p->num_vertices; ++i) {
        const mxs_vector *a = &r->vpool[r->vertex_list[voff + i]];
        const mxs_vector *b = &r->vpool[r->vertex_list[voff + (i + 1) % p->num_vertices]];
        mxs_vector e, d;
        float side;

        e.x = b->x - a->x;
        e.y = b->y - a->y;
        e.z = b->z - a->z;
        d.x = point->x - a->x;
        d.y = point->y - a->y;
        d.z = point->z - a->z;
        // (e × d) · n: which side of the edge, scaled by the edge length.
        side = (e.y * d.z - e.z * d.y) * n->x + (e.z * d.x - e.x * d.z) * n->y + (e.x * d.y - e.y * d.x) * n->z;
        if (side > RAY_EPSILON * sqrtf(e.x * e.x + e.y * e.y + e.z * e.z)) {
            if (sign < 0)
                return FALSE;
            sign = 1;
        } else if (side < -RAY_EPSILON * sqrtf(e.x * e.x + e.y * e.y + e.z * e.z)) {
            if (sign > 0)
                return FALSE;
            sign = -1;
        }
    }
    return TRUE;
}

// TRUE when the segment from (in cell) to reaches to without leaving the
// world through a wall.
int PortalRaycast(int cell, const mxs_vector *from, const mxs_vector *to)
{
    mxs_vector dir;
    float t = 0;
    int step;

    dir.x = to->x - from->x;
    dir.y = to->y - from->y;
    dir.z = to->z - from->z;
    for (step = 0; step < MAX_STEPS && cell >= 0 && cell < wr_num_cells; ++step) {
        const PortalCell *r = wr_cell[cell];
        float exit = 2.0f, dn, dist;
        int plane = -1, i, voff, first, next = -1;
        mxs_vector point;

        for (i = 0; i < r->num_planes; ++i) {
            const PortalPlane *p = &r->plane_list[i];

            dn = p->normal.x * dir.x + p->normal.y * dir.y + p->normal.z * dir.z;
            if (dn >= 0)
                continue;
            dist = PortalDistPointFromPlane(p, from);
            if (-dist / dn < exit) {
                exit = -dist / dn;
                plane = i;
            }
        }
        // The end is in this cell.
        if (plane < 0 || exit >= 1.0f)
            return TRUE;
        if (exit < t)
            exit = t;
        point.x = from->x + dir.x * exit;
        point.y = from->y + dir.y * exit;
        point.z = from->z + dir.z * exit;
        first = r->num_polys - r->num_portal_polys;
        for (i = 0, voff = 0; i < r->num_polys; voff += r->poly_list[i].num_vertices, ++i) {
            const PortalPolygon *p = &r->poly_list[i];

            if (i < first || p->planeid != plane)
                continue;
            if (InPolygon(r, p, voff, &r->plane_list[plane].normal, &point)) {
                next = p->destination;
                break;
            }
        }
        if (next < 0)
            return FALSE;
        cell = next;
        t = exit;
    }
    return FALSE;
}
