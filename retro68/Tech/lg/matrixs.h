// Thief PPC: x:\prj\tech\h\matrixs.h: the vector and matrix types of the
// mx library (3 floats, 12 bytes on disk), and its angles: 65536 per
// turn, a vector of them about x (bank), y (pitch) and z (heading).
// Usable from C and C++.
#ifndef MATRIXS_H
#define MATRIXS_H

typedef struct mxs_vector {
    float x, y, z;
} mxs_vector;

typedef unsigned short mxs_ang;

typedef struct mxs_angvec {
    mxs_ang tx, ty, tz;
} mxs_angvec;

#endif
