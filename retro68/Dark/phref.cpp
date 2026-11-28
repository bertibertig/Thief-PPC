// Thief PPC: src\physics\phref.cpp (Dromed.exe module phref.obj), the
// physics' ref system: the models listed by the world rep cells their
// bounding box reaches (PortalCellsInArea from the centre's cell, at most
// 64), so a moving model only checks the models in its own cells
// (phcore.cpp CheckModelObjectCollisions).
//
// The original registers it with the object ref system (refsys.c, a list
// per cell, ObjRefSystemRegister) and updates a model's refs each time it
// moves (PhysUpdateRefs, its box widened by the move). The port keeps a
// list per cell and each model's cells: all models are filed after the
// load (PhysRefSystemRebuild), a model that moved (a door, each physics
// frame while it moves) is taken out of its cells and filed again
// (PhysRefUpdate). The player's cells are found anew each frame
// (phcore.cpp).

#include "phmod.h"

#include <stdlib.h>
#include <string.h>

// phref.cpp OUR_MAX_REFS
#define kMaxRefs 64

struct sRefCell {
    sPhysObjModel **refs;
    int count, size;
};

static sRefCell *s_pCells;
static int s_nRefCells;

static void ForgetModelCells(sPhysObjModel *model)
{
    free(model->refCells);
    model->refCells = NULL;
    model->numRefCells = 0;
}

// Dromed.exe 0x005271A0
void PhysRefSystemClear(void)
{
    int i;

    for (i = 0; i < s_nRefCells; ++i)
        free(s_pCells[i].refs);
    free(s_pCells);
    s_pCells = NULL;
    s_nRefCells = 0;
    for (i = 0; i < g_nPhysObjModels; ++i)
        ForgetModelCells(&g_aPhysObjModels[i]);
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

static void AddRef(int cell, sPhysObjModel *model)
{
    sRefCell *c = &s_pCells[cell];

    if (c->count == c->size) {
        int n = c->size ? c->size * 2 : 4;
        sPhysObjModel **p = (sPhysObjModel **)realloc(c->refs, n * sizeof(sPhysObjModel *));

        if (p == NULL)
            return;
        c->refs = p;
        c->size = n;
    }
    c->refs[c->count++] = model;
}

static void RemoveRef(int cell, sPhysObjModel *model)
{
    sRefCell *c;
    int i;

    if (cell < 0 || cell >= s_nRefCells)
        return;
    c = &s_pCells[cell];
    for (i = 0; i < c->count; ++i) {
        if (c->refs[i] == model) {
            c->refs[i] = c->refs[--c->count];
            return;
        }
    }
}

// PhysUpdateRefs (phref.cpp, from the model's position change): out of
// the old cells, into the cells the box reaches now. An inactive model
// has none.
void PhysRefUpdate(sPhysObjModel *model)
{
    int cells[kMaxRefs], i, n;

    if (s_pCells == NULL)
        return;
    for (i = 0; i < model->numRefCells; ++i)
        RemoveRef(model->refCells[i], model);
    if (!model->active) {
        ForgetModelCells(model);
        return;
    }
    n = ModelCells(model, cells);
    if (n > model->numRefCells || model->refCells == NULL) {
        int *p = (int *)realloc(model->refCells, (n > 0 ? n : 1) * sizeof(int));

        if (p == NULL) {
            ForgetModelCells(model);
            return;
        }
        model->refCells = p;
    }
    model->numRefCells = 0;
    for (i = 0; i < n; ++i) {
        if (cells[i] < 0 || cells[i] >= s_nRefCells)
            continue;
        AddRef(cells[i], model);
        model->refCells[model->numRefCells++] = cells[i];
    }
}

// Dromed.exe 0x005272B0 (PhysRefSystemRebuild): every active model into
// the cells it reaches (PhysRefSystemResize's per-cell table included).
void PhysRefSystemRebuild(void)
{
    int i;

    PhysRefSystemClear();
    if (wr_num_cells == 0)
        return;
    s_pCells = (sRefCell *)calloc(wr_num_cells, sizeof(sRefCell));
    if (s_pCells == NULL)
        return;
    s_nRefCells = wr_num_cells;
    for (i = 0; i < g_nPhysObjModels; ++i)
        PhysRefUpdate(&g_aPhysObjModels[i]);
}

int PhysRefsInCell(int cell, sPhysObjModel *const **list)
{
    if (s_pCells == NULL || cell < 0 || cell >= s_nRefCells) {
        *list = NULL;
        return 0;
    }
    *list = s_pCells[cell].refs;
    return s_pCells[cell].count;
}

// PhysUpdateRefsCore's bins (phref.cpp) for the player: the cells of its
// box from the seed.
int PhysRefCellsOfBox(const mxs_vector &bmin, const mxs_vector &bmax, Location *seed, int *cells, int max)
{
    if (s_pCells == NULL)
        return 0;
    return PortalCellsInArea(cells, max, &bmin, &bmax, seed);
}
