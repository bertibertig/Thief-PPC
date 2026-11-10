// Thief PPC: src\physics\phutils.cpp (Dromed.exe module phutils.obj):
// removing the parts of a velocity that point into constraining surfaces.

#include "phmod.h"

#include <math.h>

#define MAX_NUM_CONSTRAINTS 32

static inline float Dot(const mxs_vector &a, const mxs_vector &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Dromed.exe 0x00528660: the component into the surface goes.
void PhysRemNormComp(mxs_vector *vec, const mxs_vector &norm)
{
    float dp = Dot(*vec, norm);

    if (dp > 0)
        dp = 0;
    vec->x -= norm.x * dp;
    vec->y -= norm.y * dp;
    vec->z -= norm.z * dp;
}

// Dromed.exe 0x005286D0: in a crease of two surfaces only the part along
// the crease stays.
void PhysRemNormComp(mxs_vector *vec, const mxs_vector &norm1, const mxs_vector &norm2)
{
    mxs_vector cross;
    float len, dp;

    cross.x = norm1.y * norm2.z - norm1.z * norm2.y;
    cross.y = norm1.z * norm2.x - norm1.x * norm2.z;
    cross.z = norm1.x * norm2.y - norm1.y * norm2.x;
    if (cross.x == 0 && cross.y == 0 && cross.z == 0) {
        PhysRemNormComp(vec, norm1);
        PhysRemNormComp(vec, norm2);
        return;
    }
    len = sqrtf(Dot(cross, cross));
    cross.x /= len;
    cross.y /= len;
    cross.z /= len;
    dp = Dot(*vec, cross);
    vec->x = cross.x * dp;
    vec->y = cross.y * dp;
    vec->z = cross.z * dp;
}

// Dromed.exe 0x00528430
void PhysRemNormComp(mxs_vector *vec, const mxs_vector *normList, int size)
{
    mxs_vector orig = *vec;
    int count = size > MAX_NUM_CONSTRAINTS ? MAX_NUM_CONSTRAINTS : size;
    int i, realCount = 0, real1 = -1, real2 = -1;

    // Two surfaces against the movement: a crease, if removing either
    // one's part still leaves the movement going into the other.
    for (i = 0; i < count; ++i) {
        if (Dot(*vec, normList[i]) <= 0.0f) {
            if (++realCount > 2)
                break;
            if (real1 == -1)
                real1 = i;
            else
                real2 = i;
        }
    }
    if (realCount == 2) {
        mxs_vector test = *vec;

        PhysRemNormComp(&test, normList[real1]);
        if (Dot(test, normList[real2]) <= 0.0f) {
            test = *vec;
            PhysRemNormComp(&test, normList[real2]);
            if (Dot(test, normList[real1]) <= 0.0f) {
                PhysRemNormComp(vec, normList[real1], normList[real2]);
                return;
            }
        }
    }
    for (i = 0; i < count; ++i) {
        if (Dot(*vec, normList[i]) <= 0.0f)
            PhysRemNormComp(vec, normList[i]);
    }
    // Turned backwards, or still going into a surface: stop.
    if (Dot(*vec, orig) < 0.0f)
        vec->x = vec->y = vec->z = 0;
    for (i = 0; i < count; ++i) {
        if (Dot(*vec, normList[i]) < -0.0001f) {
            vec->x = vec->y = vec->z = 0;
            break;
        }
    }
}
