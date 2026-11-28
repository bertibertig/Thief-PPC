// Thief PPC: src\sim\roomutil.cpp (Dromed.exe module roomutil.obj).
//
// 1.37 evaluates the sum on the x87 in extended precision and compares it
// with the double ON_PLANE_EPSILON; the port evaluates it in double,
// which decides the same for every point that is not within a few ulps
// of a plane.

#include "roomutil.h"

// Dromed.exe 0x004D4FD0: x*nx + (y*ny + z*nz) + d, in that order.
double PointPlaneDist(const tPlane &plane, const mxs_vector &pt)
{
    return (double)pt.x * plane.normal.x + ((double)pt.y * plane.normal.y + (double)pt.z * plane.normal.z) +
           plane.d;
}
