// Thief PPC: portal\portwatr.c: the texture of a moving water surface.
#ifndef PORTWATR_H
#define PORTWATR_H

#include "wrdb.h"

// The texture mapping of a medium boundary drawn with a cell motion:
// the motion's centre as the anchor and u, v of 4 world units each,
// turned by the motion's angle in the plane of its major axis and
// projected onto the polygon's plane; all three in camera space. Sets
// render->texture_mag to the longer of u and v.
void portal_position_portal_texture(mxs_vector *dest_u, mxs_vector *dest_v, mxs_vector *dest_anchor,
                                    PortalPolyRender *render, const PortalPlane *plane,
                                    const PortalCellMotion *motion);

#endif
