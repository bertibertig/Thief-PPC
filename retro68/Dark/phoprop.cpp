// Thief PPC: src\physics\phoprop.cpp (Dromed.exe module phoprop.obj), the
// physics' object properties; here the rope's: DeployRope hangs a rope
// (PhysRope: length, deployed, desired length) from its object.

#include "phmod.h"

#include <string.h>

#include "appagg.h"
#include "objpos.h"
#include "propman.h"
#include "property.h"
#include "UnportedProps.h"
#include "thief_platform.h"

// The PhysRope block (the store's copy, native order: UnportedProps.cpp
// swaps it by its layout "3l").
static float BlockFloat(const uchar *p)
{
    float f;

    memcpy(&f, p, 4);
    return f;
}

static long BlockLong(const uchar *p)
{
    long l;

    memcpy(&l, p, 4);
    return l;
}

// Dromed.exe 0x00520350 (DeployRope): from the object's position down
// by the desired length plus 1; a floor before that makes the rope 1
// shorter than the drop to it. A deployed rope's eight points hang from
// the top. Port: the points at rest straight down, point i i/8 of the
// length below the top (where 1.37's rope springs pull them from the
// top, where DeployRope puts them all); the rope does not swing (no rope
// dynamics). An undeployed (coiled) rope keeps its saved points. The new
// length is not written back to the property.
int DeployRope(sPhysObjModel *model)
{
    IPropertyManager *propMan = AppGetObj(IPropertyManager);
    IProperty *prop = propMan->GetPropertyNamed("PhysRope");
    IUnportedBlockProperty *block = NULL;
    const uchar *v = NULL;
    float length, desired;
    long deployed;
    Location start, end, hit;
    int i;

    if (prop != NULL) {
        prop->QueryInterface(&IID_IUnportedBlockProperty, (void **)&block);
        prop->Release();
    }
    propMan->Release();
    if (block == NULL)
        return FALSE;
    if (!block->Get(model->obj, (void **)&v) || v == NULL) {
        block->Release();
        return FALSE;
    }
    length = BlockFloat(v);
    deployed = BlockLong(v + 4);
    desired = BlockFloat(v + 8);
    block->Release();
    if (!deployed)
        return TRUE;
    MakeLocationFromVector(&start, &model->pos.loc.vec);
    if (ComputeCellForLocation(&start) == CELL_INVALID)
        return FALSE;
    MakeHintedLocationFromVector(&end, &start.vec, &start);
    end.vec.z -= desired + 1.0f;
    if (!PortalRaycast(&start, &end, &hit, 1))
        length = start.vec.z - hit.vec.z - 1.0f;
    else
        length = desired;
    for (i = 0; i < model->numSubModels; ++i) {
        model->subLoc[i] = model->pos.loc.vec;
        model->subLoc[i].z -= i * length / 8.0f;
    }
    PhysRefUpdate(model);
    return TRUE;
}
