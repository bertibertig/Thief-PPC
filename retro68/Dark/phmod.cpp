// Thief PPC: src\physics\phmod.cpp (Dromed.exe module phmod.obj), the
// physics model's frame update: constraints from contacts, the target and
// end locations of the model and its submodels (the head on its spring),
// the player's guard against walking off ledges, and the terrain contact
// lists. Player only (phmod.h).

#include "phmod.h"

#include <math.h>
#include <string.h>

static inline float Dot(const mxs_vector &a, const mxs_vector &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline int EqualVectors(const mxs_vector &a, const mxs_vector &b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

// A changed location: its cell becomes the hint (UpdateChangedLocation).
void PhysSetLocation(Location *loc, const mxs_vector &vec)
{
    loc->vec = vec;
    UpdateChangedLocation(loc);
}

void PhysClearConstraints(sPhysModel *model)
{
    int i;

    model->numConstraints = 0;
    for (i = 0; i < model->numSubModels; ++i)
        model->sub[i].numConstraints = 0;
}

// Dromed.exe 0x00516A20 (cPhysModel::AddConstraint(int, int, const
// mxs_vector &)): the normal goes to the model's and the submodel's lists
// unless both have it.
void PhysAddConstraint(sPhysModel *model, int subModId, const mxs_vector &norm)
{
    sPhysSubModel *sub = &model->sub[subModId];
    int inModel = FALSE, inSub = FALSE, j;

    for (j = 0; j < model->numConstraints; ++j) {
        if (EqualVectors(model->constraints[j], norm)) {
            inModel = TRUE;
            break;
        }
    }
    for (j = 0; j < sub->numConstraints; ++j) {
        if (EqualVectors(sub->constraints[j], norm)) {
            inSub = TRUE;
            break;
        }
    }
    if (inModel && inSub)
        return;
    if (model->numConstraints < PHYS_MAX_CONSTRAINTS)
        model->constraints[model->numConstraints++] = norm;
    if (sub->numConstraints < PHYS_MAX_CONSTRAINTS)
        sub->constraints[sub->numConstraints++] = norm;
}

// Dromed.exe 0x00516D30 (the velocity constraints of moving terrain and
// the player's squish test are not here: no moving terrain yet).
void PhysApplyConstraints(sPhysModel *model, mxs_vector *vec)
{
    if (model->numConstraints > 0)
        PhysRemNormComp(vec, model->constraints, model->numConstraints);
}

// Dromed.exe 0x005170B0
void PhysApplyConstraints(sPhysModel *model, int subModId, mxs_vector *vec)
{
    if (model->sub[subModId].numConstraints > 0)
        PhysRemNormComp(vec, model->sub[subModId].constraints, model->sub[subModId].numConstraints);
}

// Dromed.exe 0x005183C0 (no rotational velocity: the player turns
// directly).
static void UpdateTargetLocation(sPhysModel *model, float dt)
{
    mxs_vector velocity = model->velocity;

    PhysApplyConstraints(model, &velocity);
    model->velocity = velocity;
    model->pos.target.vec.x = model->pos.loc.vec.x + velocity.x * dt;
    model->pos.target.vec.y = model->pos.loc.vec.y + velocity.y * dt;
    model->pos.target.vec.z = model->pos.loc.vec.z + velocity.z * dt;
}

// Dromed.exe 0x00517C80
static void UpdateEndLocation(sPhysModel *model)
{
    model->pos.end.vec = model->pos.target.vec;
    model->pos.end.cell = CELL_INVALID;
    model->pos.end.hint = model->pos.loc.hint;
}

// Dromed.exe 0x00518DD0: the player's submodels sit at their offsets,
// turned by the model's heading only.
static void UpdateTargetLocation(sPhysModel *model, int i)
{
    sPhysSubModel *sub = &model->sub[i];
    mxs_vector offset, motion;
    float h = model->heading * (3.14159265f / 180.0f), c = cosf(h), s = sinf(h);

    PlayerMotionGetOffset(i, &motion);
    offset.x = sub->offset.x + motion.x;
    offset.y = sub->offset.y + motion.y;
    offset.z = sub->offset.z + motion.z;
    sub->pos.target.vec.x = model->pos.target.vec.x + c * offset.x - s * offset.y;
    sub->pos.target.vec.y = model->pos.target.vec.y + s * offset.x + c * offset.y;
    sub->pos.target.vec.z = model->pos.target.vec.z + offset.z;
}

// Dromed.exe 0x005191B0: a submodel on a spring (the head) follows its
// target with velocity (target − position)·tension/dt, half of it
// vertically, plus its old velocity damped; at the start of a frame only.
// Other submodels take the model's velocity.
static void UpdateSpringMechanics(sPhysModel *model, int i, float dt)
{
    sPhysSubModel *sub = &model->sub[i];

    if (sub->springTension > 0.0f && model->currentTime == 0.0f) {
        mxs_vector velocity;
        float tension, damping;

        if (dt > 0.05f)
            dt = 0.05f;
        if (dt < 0.001f)
            dt = 0.001f;
        tension = sub->springTension / dt;
        damping = sub->springDamping + (1.0f - sub->springDamping) * dt;
        velocity.x = (sub->pos.target.vec.x - sub->pos.loc.vec.x) * tension;
        velocity.y = (sub->pos.target.vec.y - sub->pos.loc.vec.y) * tension;
        velocity.z = (sub->pos.target.vec.z - sub->pos.loc.vec.z) * tension * 0.5f;
        velocity.x += sub->velocity.x * damping;
        velocity.y += sub->velocity.y * damping;
        velocity.z += sub->velocity.z * damping;
        PhysApplyConstraints(model, i, &velocity);
        sub->velocity = velocity;
        return;
    }
    sub->velocity = model->velocity;
}

// Dromed.exe 0x00517D10
static void UpdateEndLocation(sPhysModel *model, int i, float dt)
{
    sPhysSubModel *sub = &model->sub[i];
    mxs_vector motion;

    PlayerMotionGetOffset(i, &motion);
    if (sub->springTension > 0.0f || motion.x != 0 || motion.y != 0 || motion.z != 0) {
        sub->pos.end.vec.x = sub->pos.loc.vec.x + sub->velocity.x * dt;
        sub->pos.end.vec.y = sub->pos.loc.vec.y + sub->velocity.y * dt;
        sub->pos.end.vec.z = sub->pos.loc.vec.z + sub->velocity.z * dt;
    } else
        sub->pos.end.vec = sub->pos.target.vec;
    sub->pos.end.cell = CELL_INVALID;
    sub->pos.end.hint = sub->pos.loc.hint;
}

// Dromed.exe 0x00517FA0: standing (a foot contact) and slower than 90 %
// of the walk, the player does not step where the floor is more than 9
// below the foot's target.
static void PreventPlayerFall(sPhysModel *model)
{
    sPhysSubModel *foot = &model->sub[PLAYER_FOOT];
    float speed = GetTransSpeedScale() * 5.5f;
    Location start, end, hit;
    int i;

    speed *= GetPlayerMode() == kPM_Crouch ? 0.6f : 0.9f;
    if (foot->numFace == 0 || Dot(model->velocity, model->velocity) >= speed * speed)
        return;
    MakeHintedLocationFromVector(&start, &foot->pos.target.vec, &foot->pos.loc);
    MakeLocationFromVector(&end, &start.vec);
    end.vec.z -= 9.0f;
    if (!PortalRaycast(&start, &end, &hit, 0))
        return;
    model->pos.target.vec = model->pos.loc.vec;
    model->pos.end.vec = model->pos.loc.vec;
    for (i = 0; i < model->numSubModels; ++i) {
        model->sub[i].pos.target.vec = model->sub[i].pos.loc.vec;
        model->sub[i].pos.end.vec = model->sub[i].pos.loc.vec;
    }
}

// Dromed.exe 0x00518300
void PhysUpdateModel(sPhysModel *model, float dt)
{
    int i;

    UpdateTargetLocation(model, dt);
    UpdateEndLocation(model);
    for (i = 0; i < model->numSubModels; ++i) {
        UpdateTargetLocation(model, i);
        UpdateSpringMechanics(model, i, dt);
        UpdateEndLocation(model, i, dt);
    }
    PreventPlayerFall(model);
}

// cPhysModel::CreateTerrainContact(int, cFacePoly *, ObjID): once per
// polygon. Returns the contact's index.
int PhysCreateFaceContact(sPhysModel *model, int subModId, int cell, int poly)
{
    sPhysSubModel *sub = &model->sub[subModId];
    int i;

    for (i = 0; i < sub->numFace; ++i) {
        if (sub->face[i].cell == cell && sub->face[i].poly == poly)
            return i;
    }
    if (sub->numFace == PHYS_MAX_CONTACTS)
        return -1;
    PhysMakeFaceContact(&sub->face[sub->numFace], cell, poly);
    return sub->numFace++;
}

void PhysCreateEdgeContact(sPhysModel *model, int subModId, const mxs_vector &start, const mxs_vector &end)
{
    sPhysSubModel *sub = &model->sub[subModId];
    int i;

    for (i = 0; i < sub->numEdge; ++i) {
        if (EqualVectors(sub->edge[i].start, start) && EqualVectors(sub->edge[i].end, end))
            return;
    }
    if (sub->numEdge == PHYS_MAX_CONTACTS)
        return;
    sub->edge[sub->numEdge].start = start;
    sub->edge[sub->numEdge].end = end;
    ++sub->numEdge;
}

void PhysCreateVertexContact(sPhysModel *model, int subModId, const mxs_vector &point)
{
    sPhysSubModel *sub = &model->sub[subModId];
    int i;

    for (i = 0; i < sub->numVertex; ++i) {
        if (EqualVectors(sub->vertex[i].point, point))
            return;
    }
    if (sub->numVertex == PHYS_MAX_CONTACTS)
        return;
    sub->vertex[sub->numVertex++].point = point;
}

void PhysDestroyFaceContact(sPhysModel *model, int subModId, int index)
{
    sPhysSubModel *sub = &model->sub[subModId];

    memmove(&sub->face[index], &sub->face[index + 1], (sub->numFace - index - 1) * sizeof(sub->face[0]));
    --sub->numFace;
}

void PhysDestroyAllTerrainContacts(sPhysModel *model, int subModId)
{
    model->sub[subModId].numFace = model->sub[subModId].numEdge = model->sub[subModId].numVertex = 0;
}

int PhysInTerrainContact(const sPhysModel *model)
{
    int i;

    for (i = 0; i < model->numSubModels; ++i) {
        if (model->sub[i].numFace || model->sub[i].numEdge || model->sub[i].numVertex)
            return TRUE;
    }
    return FALSE;
}
