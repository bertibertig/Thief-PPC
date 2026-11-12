// Thief PPC: the transformed point of x:\prj\tech\libsrc\r3d (r3ds.h), the
// vertex lgd3d's primitives take. Layout as Dromed.exe uses it (0x2C
// bytes: cD6Primitives::Trifan 0x00626FF0 reads sx/sy at +0x10/+0x14, w at
// +0x18, u/v at +0x24/+0x28; LitTrifan the light at +0x20).
#ifndef R3DS_H
#define R3DS_H

#include "lg.h"
#include "matrixs.h"

typedef long fix;              // 16.16

struct grs_point {
    fix sx, sy;                // +0x10 screen position
    float w;                   // +0x18 1 / z
    ulong flags;               // +0x1C
    float i, u, v;             // +0x20 light, texture coordinates
};

struct r3s_point {
    mxs_vector p;              // +0x00 camera space, z forward
    ulong ccodes;              // +0x0C clip codes
    grs_point grp;
};

typedef r3s_point *r3s_phandle;

#endif
