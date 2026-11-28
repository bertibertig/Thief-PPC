// Thief PPC: src\physics\phmodutl.cpp (Dromed.exe module phmodutl.obj):
// the distance and normal between two models' submodels
// (PhysGetObjsNorm), for the player's submodel (a sphere or point)
// against an object's.
//
// The original dispatches by both submodels' types (a table of 5 x 5);
// the player's side is always a sphere or point here. A sphere hat's top
// (its submodel 1, a face made from the hat: cFaceContact(cPhysSphereModel
// *, float)) is taken as a sphere: no sphere hats in the training mission.

#include "phmod.h"

#include <math.h>

// Dromed.exe 0x0051EC10 (PhysGetObjsNorm): the normal from the object to
// the player's submodel, the distance between their surfaces returned.
float PhysGetObjsNorm(const sPhysModel *model, int subModId, const sPhysObjModel *model2, int subModId2,
                      mxs_vector *normal)
{
    const mxs_vector &p = model->sub[subModId].pos.loc.vec;
    float radius = model->sub[subModId].radius;

    if (model2->type[0] == kPMT_OBB) {
        // GetSphereVsOBBNormal: the face's normal, the distance to its
        // plane.
        mxs_vector normals[6];
        float constants[6];
        int side = subModId2 < 0 ? -(subModId2 + 1) : subModId2;

        PhysOBBGetNormals(model2, normals);
        PhysOBBGetConstants(model2, normals, constants);
        *normal = normals[side];
        return normal->x * p.x + normal->y * p.y + normal->z * p.z - constants[side] - radius;
    }
    // GetSphereVsSphereNormal
    {
        const mxs_vector &q = model2->subLoc[subModId2];
        float mag;

        normal->x = p.x - q.x;
        normal->y = p.y - q.y;
        normal->z = p.z - q.z;
        mag = sqrtf(normal->x * normal->x + normal->y * normal->y + normal->z * normal->z);
        if (mag > 0) {
            normal->x /= mag;
            normal->y /= mag;
            normal->z /= mag;
        }
        return mag - radius - model2->radius[subModId2];
    }
}
