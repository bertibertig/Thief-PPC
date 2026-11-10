// Thief PPC: portal\portwatr.c (see portwatr.h).
//
// portal_position_portal_texture (Dromed.exe 0x00554AA0) ignores the
// polygon's own texture axes: the anchor is the motion's centre put into
// the plane (its coordinate along the major axis derived from the other
// two, 0x00554D90/0x00554DD0/0x00554E10; a plane parallel to that axis
// leaves the point alone), u and v are TEXTURE_UNIT_LENGTH (4.0,
// 0x0068D100) long, turned by the angle, and projected the same way, so
// neighbouring surfaces that are nearly level line up.

#include "portwatr.h"

#include <math.h>

#include "portal_.h"

#define TEXTURE_UNIT_LENGTH 4.0f

static void project_vector_x_onto_yz(mxs_vector *v, const PortalPlane *plane)
{
    if (plane->normal.x == 0.0f)
        return;
    v->x = (-(plane->normal.y * v->y) - (plane->normal.z * v->z) - plane->plane_constant) / plane->normal.x;
}

static void project_vector_y_onto_zx(mxs_vector *v, const PortalPlane *plane)
{
    if (plane->normal.y == 0.0f)
        return;
    v->y = (-(plane->normal.z * v->z) - (plane->normal.x * v->x) - plane->plane_constant) / plane->normal.y;
}

static void project_vector_z_onto_xy(mxs_vector *v, const PortalPlane *plane)
{
    if (plane->normal.z == 0.0f)
        return;
    v->z = (-(plane->normal.x * v->x) - (plane->normal.y * v->y) - plane->plane_constant) / plane->normal.z;
}

static float Mag(const mxs_vector *v)
{
    return sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
}

// Dromed.exe 0x00554AA0
void portal_position_portal_texture(mxs_vector *dest_u, mxs_vector *dest_v, mxs_vector *dest_anchor,
                                    PortalPolyRender *render, const PortalPlane *plane,
                                    const PortalCellMotion *motion)
{
    // mx_sin/mx_cos of an mxs_ang.
    float a = motion->angle * (6.28318531f / 65536.0f), c = cosf(a) * TEXTURE_UNIT_LENGTH,
          s = sinf(a) * TEXTURE_UNIT_LENGTH, um, vm;
    mxs_vector anchor = motion->center, u = { 0, 0, 0 }, v = { 0, 0, 0 };
    sPortalPoint p;

    switch (motion->major_axis) {
    case MEDIUM_AXIS_X:
        project_vector_x_onto_yz(&anchor, plane);
        u.y = anchor.y + c;
        u.z = anchor.z + s;
        v.y = anchor.y + s;
        v.z = anchor.z - c;
        project_vector_x_onto_yz(&u, plane);
        project_vector_x_onto_yz(&v, plane);
        break;
    case MEDIUM_AXIS_Y:
        project_vector_y_onto_zx(&anchor, plane);
        u.z = anchor.z + c;
        u.x = anchor.x + s;
        v.z = anchor.z + s;
        v.x = anchor.x - c;
        project_vector_y_onto_zx(&u, plane);
        project_vector_y_onto_zx(&v, plane);
        break;
    case MEDIUM_AXIS_Z:
        project_vector_z_onto_xy(&anchor, plane);
        u.x = anchor.x + c;
        u.y = anchor.y + s;
        v.x = anchor.x + s;
        v.y = anchor.y - c;
        project_vector_z_onto_xy(&u, plane);
        project_vector_z_onto_xy(&v, plane);
        break;
    }
    u.x -= anchor.x;
    u.y -= anchor.y;
    u.z -= anchor.z;
    v.x -= anchor.x;
    v.y -= anchor.y;
    v.z -= anchor.z;
    um = Mag(&u);
    vm = Mag(&v);
    render->texture_mag = um > vm ? um : vm;
    portal_dir_to_camera(&u, dest_u);
    portal_dir_to_camera(&v, dest_v);
    portal_to_camera(&anchor, &p);
    dest_anchor->x = p.x;
    dest_anchor->y = p.y;
    dest_anchor->z = p.z;
}
