// Thief PPC: src\portal\wrobj.h (part): an object's location in the
// world: its position, the cell it is in (-1 unknown) and a hint where
// to look first. Usable from C and C++.
#ifndef WROBJ_H
#define WROBJ_H

#include "matrixs.h"

typedef struct Location {
    mxs_vector vec;
    short cell;
    short hint;
} Location;

#endif
