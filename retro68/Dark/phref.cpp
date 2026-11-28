// Thief PPC: src\physics\phref.cpp (Dromed.exe module phref.obj), the
// physics' ref system: the models listed by the world rep cells their
// bounding box reaches (PortalCellsInArea from the centre's cell, at most
// 64), so a moving model only checks the models in its own cells
// (phcore.cpp CheckModelObjectCollisions).
//
// The original registers it with the object ref system (refsys.c, a list
// per cell, ObjRefSystemRegister) and updates a model's refs each time it
// moves (PhysUpdateRefs, its box widened by the move). The port's object
// models do not move yet (critical path step 4.3), so their lists are
// built once after the load (PhysRefSystemRebuild) as one array sorted
// by cell; the player's cells are found anew each frame (phcore.cpp).

#include "phmod.h"

#include <stdlib.h>
#include <string.h>

// phref.cpp OUR_MAX_REFS
#define kMaxRefs 64

static int *s_pCellStart;       // wr_num_cells + 1 entries
static sPhysObjModel **s_ppRefs;
static int s_nRefCells;

// Dromed.exe 0x005271A0
void PhysRefSystemClear(void)
{
    free(s_pCellStart);
    free(s_ppRefs);
    s_pCellStart = NULL;
    s_ppRefs = NULL;
    s_nRefCells = 0;
}

// PhysBinComputeFunc (phref.cpp): the cells of the model's box, seeded
// at the box's centre (the location's cell as the hint), or at the
// location when the centre is outside the world.
static int ModelCells(sPhysObjModel *model, int *cells)
{
    mxs_vector bmin, bmax, centre;
    Location seed;

    model->obbCached = FALSE;
    PhysGetAABBox(model, &bmin, &bmax);
    model->bmin = bmin;
    model->bmax = bmax;
    PhysOBBCacheFaces(model);
    centre.x = (bmin.x + bmax.x) / 2;
    centre.y = (bmin.y + bmax.y) / 2;
    centre.z = (bmin.z + bmax.z) / 2;
    if (model->pos.loc.cell == CELL_INVALID)
        ComputeCellForLocation(&model->pos.loc);
    MakeHintedLocationFromVector(&seed, &centre, &model->pos.loc);
    if (CellFromLoc(&seed) == CELL_INVALID) {
        seed = model->pos.loc;
        if (CellFromLoc(&seed) == CELL_INVALID)
            return 0;
    }
    return PortalCellsInArea(cells, kMaxRefs, &bmin, &bmax, &seed);
}

// Dromed.exe 0x005272B0 (PhysRefSystemRebuild): every active model into
// the cells it reaches (PhysRefSystemResize's per-cell table included).
void PhysRefSystemRebuild(void)
{
    int cells[kMaxRefs], i, j, n, total = 0;
    int *count;

    PhysRefSystemClear();
    if (wr_num_cells == 0)
        return;
    s_nRefCells = wr_num_cells;
    s_pCellStart = (int *)calloc(wr_num_cells + 1, sizeof(int));
    count = (int *)calloc(wr_num_cells, sizeof(int));
    if (s_pCellStart == NULL || count == NULL) {
        free(count);
        PhysRefSystemClear();
        return;
    }
    for (i = 0; i < g_nPhysObjModels; ++i) {
        if (!g_aPhysObjModels[i].active)
            continue;
        n = ModelCells(&g_aPhysObjModels[i], cells);
        for (j = 0; j < n; ++j)
            ++count[cells[j]];
        total += n;
    }
    s_ppRefs = (sPhysObjModel **)malloc((total ? total : 1) * sizeof(sPhysObjModel *));
    if (s_ppRefs == NULL) {
        free(count);
        PhysRefSystemClear();
        return;
    }
    for (i = 0; i < wr_num_cells; ++i)
        s_pCellStart[i + 1] = s_pCellStart[i] + count[i];
    memset(count, 0, wr_num_cells * sizeof(int));
    for (i = 0; i < g_nPhysObjModels; ++i) {
        if (!g_aPhysObjModels[i].active)
            continue;
        n = ModelCells(&g_aPhysObjModels[i], cells);
        for (j = 0; j < n; ++j)
            s_ppRefs[s_pCellStart[cells[j]] + count[cells[j]]++] = &g_aPhysObjModels[i];
    }
    free(count);
}

int PhysRefsInCell(int cell, sPhysObjModel *const **list)
{
    if (s_pCellStart == NULL || cell < 0 || cell >= s_nRefCells) {
        *list = NULL;
        return 0;
    }
    *list = &s_ppRefs[s_pCellStart[cell]];
    return s_pCellStart[cell + 1] - s_pCellStart[cell];
}

// PhysUpdateRefsCore's bins (phref.cpp) for the player: the cells of its
// box from the seed.
int PhysRefCellsOfBox(const mxs_vector &bmin, const mxs_vector &bmax, Location *seed, int *cells, int max)
{
    if (s_pCellStart == NULL)
        return 0;
    return PortalCellsInArea(cells, max, &bmin, &bmax, seed);
}
