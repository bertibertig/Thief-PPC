// Thief PPC: src\sim\roomutil.h: the room system's geometry helper.
#ifndef ROOMUTIL_H
#define ROOMUTIL_H

#include "roombase.h"

// The signed distance of the point from the plane (positive in front of
// it, that is outside the room).
double PointPlaneDist(const tPlane &plane, const mxs_vector &pt); // Dromed.exe 0x004D4FD0

#endif
