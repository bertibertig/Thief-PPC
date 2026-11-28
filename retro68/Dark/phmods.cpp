// Thief PPC: src\physics\phmods.cpp (Dromed.exe module phmods.obj), the
// physics' set of models (cPhysModels, g_PhysModels): the objects' models
// of PHYS_SYSTEM. The original keeps three lists (moving, stationary and
// inactive) and a hash by object; the port keeps one array (the order
// the block saved them) with the active flag, and the player's model on
// its own (g_pPlayerModel). Moving between the lists (activation, sleep)
// comes with the objects' dynamics (critical path step 4.3).

#include "phmod.h"

#include <stdlib.h>
#include <string.h>

#include "thief_platform.h"

sPhysObjModel *g_aPhysObjModels;
int g_nPhysObjModels;
static int s_nAllocated;

static int ReadInt(PhysReadFunc read)
{
    uchar b[4];

    read(b, 4, 1);
    return (int)ThiefReadLE32(b);
}

static sPhysObjModel *NewModel(void)
{
    if (g_nPhysObjModels == s_nAllocated) {
        int n = s_nAllocated ? s_nAllocated * 2 : 64;
        sPhysObjModel *p = (sPhysObjModel *)realloc(g_aPhysObjModels, n * sizeof(sPhysObjModel));

        if (p == NULL)
            return NULL;
        g_aPhysObjModels = p;
        s_nAllocated = n;
    }
    return &g_aPhysObjModels[g_nPhysObjModels];
}

// One model of a list: its type, then the model. FALSE when the record
// cannot be read on (an unknown type, a BSP model, a bad count).
static int ReadModel(PhysReadFunc read, int active)
{
    int type = ReadInt(read);
    sPhysObjModel *model = NewModel();

    if (model == NULL)
        return FALSE;
    switch (type) {
    case kPMT_Sphere:
    case kPMT_Point:
    case kPMT_SphereHat:
        if (!PhysReadObjModel(model, read))
            return FALSE;
        PhysReadSphereModel(model, read);
        break;
    case kPMT_OBB:
        if (!PhysReadObjModel(model, read))
            return FALSE;
        PhysReadOBBModel(model, read);
        break;
    default:
        // kPMT_BSP (cPhysBSPModel) is not in Thief's files; its record
        // is not reconstructed, so the rest of the block is lost.
        ThiefLogAlways("physics: model type %d in PHYS_SYSTEM not read", type);
        return FALSE;
    }
    model->active = active;
    ++g_nPhysObjModels;
    return TRUE;
}

// Dromed.exe 0x0051AE10 (cPhysModels::Read): the moving, the stationary
// and the inactive models (a count each), then (version 23 on) the
// deferred velocities (20 bytes each; dropped: nothing waits for them
// before the objects move).
void PhysModelsRead(PhysReadFunc read)
{
    int list, count, i;

    for (list = 0; list < 3; ++list) {
        count = ReadInt(read);
        for (i = 0; i < count; ++i) {
            if (!ReadModel(read, list < 2))
                return;
        }
    }
    if (g_PhysVersion >= 23) {
        uchar b[20];

        count = ReadInt(read);
        for (i = 0; i < count; ++i)
            read(b, 20, 1);
    }
}

// Dromed.exe 0x0051B7A0 (cPhysModels::DestroyAll)
void PhysModelsDestroyAll(void)
{
    int i;

    PhysClearPassThru();
    // Port: the player's contacts point into the array (cleared without
    // the scripts' messages); the objects' simulations go with it.
    if (g_pPlayerModel != NULL) {
        for (i = 0; i < g_pPlayerModel->numSubModels; ++i)
            g_pPlayerModel->sub[i].numObj = 0;
        g_pPlayerModel->climbingObj = OBJ_NULL;
        g_pPlayerModel->ropeSegment = -1;
    }
    PhysClearMovingModels();
    for (i = 0; i < g_nPhysObjModels; ++i)
        PhysFreeObjModelDyn(&g_aPhysObjModels[i]);
    PhysRefSystemClear();
    free(g_aPhysObjModels);
    g_aPhysObjModels = NULL;
    g_nPhysObjModels = s_nAllocated = 0;
}

// cPhysModels::Get (inlined in 1.37: the hash by object).
sPhysObjModel *PhysModelsGet(ObjID obj)
{
    int i;

    for (i = 0; i < g_nPhysObjModels; ++i) {
        if (g_aPhysObjModels[i].obj == obj)
            return &g_aPhysObjModels[i];
    }
    return NULL;
}
