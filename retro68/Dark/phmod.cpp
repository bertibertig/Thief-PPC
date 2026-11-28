// Thief PPC: src\physics\phmod.cpp (Dromed.exe module phmod.obj), the
// physics model's frame update: constraints from contacts, the target and
// end locations of the model and its submodels (the head on its spring),
// the player's guard against walking off ledges, and the terrain contact
// lists; for the objects' models the common part of their PHYS_SYSTEM
// record (cPhysModel(PhysReadWrite), re/formats/physsys.md), and the
// limits and controls a door moves with (doorphys.cpp).

#include "phmod.h"
#include "phmsg.h"

#include <math.h>
#include <string.h>

#include "appagg.h"
#include "iobjsys.h"
#include "propman.h"
#include "property.h"
#include "thief_platform.h"

// g_PhysVersion (physapi.cpp): the version of the block being
// read (PhysRead sets it, then the current one).
int g_PhysVersion;

// The record's fields, little-endian on disk.
static int ReadInt(PhysReadFunc read)
{
    uchar b[4];

    read(b, 4, 1);
    return (int)ThiefReadLE32(b);
}

static float ReadFloat(PhysReadFunc read)
{
    uchar b[4];
    uint u;
    float f;

    read(b, 4, 1);
    u = ThiefReadLE32(b);
    memcpy(&f, &u, 4);
    return f;
}

static float FloatAt(const uchar *b)
{
    uint u = ThiefReadLE32(b);
    float f;

    memcpy(&f, &u, 4);
    return f;
}

static void Skip(PhysReadFunc read, unsigned size)
{
    uchar b[128];

    while (size > 0) {
        unsigned n = size < sizeof(b) ? size : (unsigned)sizeof(b);

        read(b, n, 1);
        size -= n;
    }
}

// cPhysPos (72 bytes): the Position (22 bytes: location, cell, hint,
// facing) now, at the end and the target of the move, 2 bytes padding
// and the model pointer. The location is the one kept; its cell is found
// again (the saved one becomes the hint).
static void ReadPhysPos(PhysReadFunc read, Position *pos)
{
    uchar b[72];

    read(b, 72, 1);
    pos->loc.vec.x = FloatAt(b);
    pos->loc.vec.y = FloatAt(b + 4);
    pos->loc.vec.z = FloatAt(b + 8);
    pos->loc.cell = CELL_INVALID;
    pos->loc.hint = (short)ThiefReadLE16(b + 12);
    pos->fac.tx = ThiefReadLE16(b + 16);
    pos->fac.ty = ThiefReadLE16(b + 18);
    pos->fac.tz = ThiefReadLE16(b + 20);
}

// cPhysDynData (116 bytes): velocity +0x1C, mass +0x5C, elasticity +0x60.
static void ReadDynData(PhysReadFunc read, sPhysObjModel *model)
{
    uchar b[116];

    read(b, 116, 1);
    if (model == NULL)
        return;
    model->velocity.x = FloatAt(b + 0x1C);
    model->velocity.y = FloatAt(b + 0x20);
    model->velocity.z = FloatAt(b + 0x24);
    model->mass = FloatAt(b + 0x5C);
    model->elasticity = FloatAt(b + 0x60);
    model->density = FloatAt(b + 0x64);
}

// cPhysCtrlData (76 bytes): the type +8.
static void ReadCtrlData(PhysReadFunc read, sPhysObjModel *model)
{
    uchar b[76];

    read(b, 76, 1);
    if (model != NULL)
        model->ctrlType = ThiefReadLE32(b + 8);
}

static int IsRelevant(const char *name, ObjID obj)
{
    IPropertyManager *propMan = AppGetObj(IPropertyManager);
    IProperty *prop = propMan->GetPropertyNamed(name);
    int relevant = prop != NULL && prop->GetID() != PROPID_NULL && prop->IsRelevant(obj);

    SafeRelease(prop);
    propMan->Release();
    return relevant;
}

// Dromed.exe 0x00514DA0 (cPhysModel::cPhysModel(PhysReadWrite)): the
// common part of a model's record by the block's version. The moving
// terrain and door flags come from their properties (when those are
// loaded already; PhysUpdateProperties sets them again after the load);
// the face-velocity and AI-collides flags (PhysFaceVel, PhysAIColl) are
// left as saved. Kept for the objects' dynamics (phcore.cpp): gravity,
// base friction, the rotation and rest axes, the centre of gravity, the
// model's own dynamics and controls. Read and dropped: medium, springs,
// attachment, climbing, rope, mantling, the squish time, the target and
// end positions, a pressure plate's limit, the submodels' dynamics and
// controls.
int PhysReadObjModel(sPhysObjModel *model, PhysReadFunc read)
{
    IObjectSystem *objSys = AppGetObj(IObjectSystem);
    Position subPos;
    int n, i, flag, count;

    memset(model, 0, sizeof(*model));
    model->obj = objSys->RemapOnLoad((ObjID)ReadInt(read));
    objSys->Release();
    model->numSubModels = n = ReadInt(read);
    model->flags = (ulong)ReadInt(read);
    if (n < 0 || n > PHYS_MAX_OBJ_SUBMODELS)
        return FALSE;
    if (IsRelevant("MovingTerrain", model->obj))
        model->flags |= kPMF_MovingTerrain;
    if (IsRelevant("RotDoor", model->obj) || IsRelevant("TransDoor", model->obj))
        model->flags |= kPMF_Door;
    model->gravity = g_PhysVersion >= 6 ? ReadFloat(read) : 1.0f;
    for (i = 0; i < n; ++i)
        model->type[i] = (ePhysModelType)ReadInt(read);
    model->baseFriction = ReadFloat(read);
    if (g_PhysVersion >= 8)
        ReadInt(read); // medium
    if (g_PhysVersion >= 11)
        Skip(read, 8 * n); // spring tension and damping
    if (g_PhysVersion >= 13)
        ReadInt(read); // point vs terrain
    if (g_PhysVersion >= 22)
        ReadInt(read); // pass-through time
    if (g_PhysVersion >= 14)
        Skip(read, 8); // attachments, attached
    model->rotAxes = 7;    // XAxis | YAxis | ZAxis
    model->restAxes = 63;  // all six
    if (g_PhysVersion >= 15) {
        model->rotAxes = ReadInt(read);
        model->restAxes = ReadInt(read);
    }
    if (g_PhysVersion >= 18)
        ReadInt(read); // climbing object
    if (g_PhysVersion >= 21)
        Skip(read, 8); // rope segment and percentage
    if (g_PhysVersion >= 19)
        Skip(read, 16); // mantling state and target
    if (g_PhysVersion >= 25)
        ReadInt(read); // last squish time
    if (g_PhysVersion >= 9) {
        for (i = 0; i < n; ++i) {
            ReadPhysPos(read, &subPos);
            model->subLoc[i] = subPos.loc.vec;
        }
        ReadPhysPos(read, &model->pos);
    } else {
        // Before 9: Position, end Position, ref and pointer.
        for (i = 0; i < n; ++i) {
            uchar b[52];

            read(b, 52, 1);
            model->subLoc[i].x = FloatAt(b);
            model->subLoc[i].y = FloatAt(b + 4);
            model->subLoc[i].z = FloatAt(b + 8);
        }
        {
            uchar b[52];

            read(b, 52, 1);
            model->pos.loc.vec.x = FloatAt(b);
            model->pos.loc.vec.y = FloatAt(b + 4);
            model->pos.loc.vec.z = FloatAt(b + 8);
            model->pos.loc.cell = CELL_INVALID;
            model->pos.loc.hint = (short)ThiefReadLE16(b + 12);
            model->pos.fac.tx = ThiefReadLE16(b + 16);
            model->pos.fac.ty = ThiefReadLE16(b + 18);
            model->pos.fac.tz = ThiefReadLE16(b + 20);
        }
    }
    model->cog.x = ReadFloat(read); // centre of gravity (m_cog)
    model->cog.y = ReadFloat(read);
    model->cog.z = ReadFloat(read);
    if (g_PhysVersion >= 10)
        Skip(read, 12 * n); // submodel offsets
    if (g_PhysVersion >= 29 && (model->flags & kPMF_PressurePlate)) {
        int state = ReadInt(read);

        if (state == 2 || state == 3)
            Skip(read, 12); // the limit it moves to
    }
    flag = ReadInt(read);
    if ((flag == 1 || flag == 2) && g_PhysVersion < 12)
        return FALSE; // cPhysDynData::LoadV11: older than Thief Gold's files
    if (flag == 1)
        ReadDynData(read, model);
    else if (flag == 2) {
        if (g_PhysVersion >= 12)
            ReadDynData(read, model);
        if (g_PhysVersion >= 28) {
            count = ReadInt(read);
            for (i = 0; i < count; ++i)
                ReadDynData(read, NULL);
        } else if (g_PhysVersion >= 12) {
            for (i = 0; i < n; ++i)
                ReadDynData(read, NULL);
        }
    }
    flag = ReadInt(read);
    if (flag == 1)
        ReadCtrlData(read, model);
    else if (flag == 2) {
        if (g_PhysVersion >= 7)
            ReadCtrlData(read, model);
        count = g_PhysVersion >= 28 ? ReadInt(read) : n;
        for (i = 0; i < count; ++i)
            ReadCtrlData(read, NULL);
    }
    return TRUE;
}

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

// Dromed.exe 0x00516860 (cPhysModel::AddConstraint(int, const
// mxs_vector &)): the normal to the model's list only, once.
void PhysAddConstraint(sPhysModel *model, const mxs_vector &norm)
{
    int j;

    for (j = 0; j < model->numConstraints; ++j) {
        if (EqualVectors(model->constraints[j], norm))
            return;
    }
    if (model->numConstraints < PHYS_MAX_CONSTRAINTS)
        model->constraints[model->numConstraints++] = norm;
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
// turned by the model's heading only. Port: an object's (a sphere model
// that does not turn, phcore.cpp) at its offset in the world.
static void UpdateTargetLocation(sPhysModel *model, int i)
{
    sPhysSubModel *sub = &model->sub[i];
    mxs_vector offset, motion;
    float h, c, s;

    if (!PhysIsPlayerModel(model)) {
        sub->pos.target.vec.x = model->pos.target.vec.x + sub->offset.x;
        sub->pos.target.vec.y = model->pos.target.vec.y + sub->offset.y;
        sub->pos.target.vec.z = model->pos.target.vec.z + sub->offset.z;
        return;
    }
    h = model->heading * (3.14159265f / 180.0f);
    c = cosf(h);
    s = sinf(h);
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
    mxs_vector motion = { 0, 0, 0 };

    if (PhysIsPlayerModel(model))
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

// Dromed.exe 0x00519930 (cPhysModel::IsRopeClimbing)
int PhysIsRopeClimbing(const sPhysModel *model)
{
    const sPhysObjModel *rope;

    if (model->climbingObj == OBJ_NULL)
        return FALSE;
    rope = PhysModelsGet(model->climbingObj);
    return rope != NULL && (rope->flags & kPMF_Rope) != 0;
}

// Dromed.exe 0x00518970 (cPhysModel::UpdateRopeClimbing): on a rope the
// model's target is held on its segment, at the share ropePct up from
// the point below, 1.0 behind it along the model's level facing and 0.1
// to the right, plus the frame's move; where that is no valid position
// the model stays. The model's facing is turned to the segment (port:
// left out, Thief's ropes hang straight down, where that changes
// nothing).
static void UpdateRopeClimbing(sPhysModel *model)
{
    const sPhysObjModel *rope;
    mxs_vector seg, target, fwd, left, delta;
    float h;
    int node;

    if (!PhysIsRopeClimbing(model))
        return;
    rope = PhysModelsGet(model->climbingObj);
    node = model->ropeSegment;
    if (node < 1 || node >= rope->numSubModels)
        return;
    seg.x = rope->subLoc[node - 1].x - rope->subLoc[node].x;
    seg.y = rope->subLoc[node - 1].y - rope->subLoc[node].y;
    seg.z = rope->subLoc[node - 1].z - rope->subLoc[node].z;
    h = model->heading * (3.14159265f / 180.0f);
    fwd.x = cosf(h);
    fwd.y = sinf(h);
    fwd.z = 0;
    left.x = -fwd.y;
    left.y = fwd.x;
    left.z = 0;
    target.x = rope->subLoc[node].x + seg.x * model->ropePct - fwd.x * 1.0f - left.x * 0.1f;
    target.y = rope->subLoc[node].y + seg.y * model->ropePct - fwd.y * 1.0f - left.y * 0.1f;
    target.z = rope->subLoc[node].z + seg.z * model->ropePct;
    target.x += model->pos.target.vec.x - model->pos.loc.vec.x;
    target.y += model->pos.target.vec.y - model->pos.loc.vec.y;
    target.z += model->pos.target.vec.z - model->pos.loc.vec.z;
    delta.x = target.x - model->pos.loc.vec.x;
    delta.y = target.y - model->pos.loc.vec.y;
    delta.z = target.z - model->pos.loc.vec.z;
    if (PhysObjValidPos(model, &delta))
        model->pos.target.vec = target;
    else
        model->pos.target.vec = model->pos.loc.vec;
}

// Dromed.exe 0x00518610 (cPhysModel::ComputeRopeSegPct), after the move:
// below the segment's lower point the model goes to the segment below
// (at its top), or off the rope's end (BreakClimb); above its upper
// point to the one above (at its bottom), at the top it stays; on it,
// how far up it is.
void PhysComputeRopeSegPct(sPhysModel *model)
{
    const sPhysObjModel *rope = PhysModelsGet(model->climbingObj);
    int node1 = model->ropeSegment, node2 = node1 - 1;
    mxs_vector seg, d;
    float len;

    if (rope == NULL || node2 < 0 || node1 >= rope->numSubModels)
        return;
    seg.x = rope->subLoc[node2].x - rope->subLoc[node1].x;
    seg.y = rope->subLoc[node2].y - rope->subLoc[node1].y;
    seg.z = rope->subLoc[node2].z - rope->subLoc[node1].z;
    d.x = model->pos.loc.vec.x - rope->subLoc[node1].x;
    d.y = model->pos.loc.vec.y - rope->subLoc[node1].y;
    d.z = model->pos.loc.vec.z - rope->subLoc[node1].z;
    if (Dot(d, seg) < 0.0f) {
        if (node1 >= rope->numSubModels - 1) {
            BreakClimb(model, FALSE, FALSE);
            return;
        }
        model->ropeSegment = node1 + 1;
        model->ropePct = 1.0f;
        return;
    }
    d.x = model->pos.loc.vec.x - rope->subLoc[node2].x;
    d.y = model->pos.loc.vec.y - rope->subLoc[node2].y;
    d.z = model->pos.loc.vec.z - rope->subLoc[node2].z;
    if (Dot(d, seg) > 0.0f) {
        if (node2 > 0) {
            model->ropeSegment = node2;
            model->ropePct = 0.0f;
        }
        return;
    }
    len = sqrtf(Dot(seg, seg));
    if (len <= 0.0f)
        return;
    d.x = model->pos.loc.vec.x - rope->subLoc[node1].x;
    d.y = model->pos.loc.vec.y - rope->subLoc[node1].y;
    d.z = model->pos.loc.vec.z - rope->subLoc[node1].z;
    model->ropePct = fabsf(Dot(d, seg) / len) / len;
}

// Dromed.exe 0x00518300
void PhysUpdateModel(sPhysModel *model, float dt)
{
    int i;

    UpdateTargetLocation(model, dt);
    UpdateRopeClimbing(model);
    UpdateEndLocation(model);
    for (i = 0; i < model->numSubModels; ++i) {
        UpdateTargetLocation(model, i);
        UpdateSpringMechanics(model, i, dt);
        UpdateEndLocation(model, i, dt);
    }
    if (PhysIsPlayerModel(model))
        PreventPlayerFall(model);
}

// Dromed.exe 0x00518360 (cPhysModel::SetTargetLocation)
void PhysSetTargetLocation(sPhysModel *model, const mxs_vector &target)
{
    int i;

    model->pos.target.vec = target;
    UpdateEndLocation(model);
    for (i = 0; i < model->numSubModels; ++i) {
        UpdateTargetLocation(model, i);
        UpdateSpringMechanics(model, i, 0.1f);
        UpdateEndLocation(model, i, 0.1f);
    }
}

void PhysUpdateSubModEndLocation(sPhysModel *model, int subModId, float dt)
{
    UpdateEndLocation(model, subModId, dt);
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
    PhysMessageContactCreate(model->obj, subModId, kContactFace, OBJ_NULL, -1);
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
    PhysMessageContactCreate(model->obj, subModId, kContactEdge, OBJ_NULL, -1);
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
    PhysMessageContactCreate(model->obj, subModId, kContactVertex, OBJ_NULL, -1);
}

void PhysDestroyFaceContact(sPhysModel *model, int subModId, int index)
{
    sPhysSubModel *sub = &model->sub[subModId];

    memmove(&sub->face[index], &sub->face[index + 1], (sub->numFace - index - 1) * sizeof(sub->face[0]));
    --sub->numFace;
    PhysMessageContactDestroy(model->obj, subModId, kContactFace, OBJ_NULL, -1);
}

void PhysDestroyAllTerrainContacts(sPhysModel *model, int subModId)
{
    sPhysSubModel *sub = &model->sub[subModId];
    int i;

    // The scripts' messages only when someone listens (the loop costs).
    if (PhysNumSubscriptions() > 0) {
        for (i = 0; i < sub->numFace; ++i)
            PhysMessageContactDestroy(model->obj, subModId, kContactFace, OBJ_NULL, -1);
        for (i = 0; i < sub->numEdge; ++i)
            PhysMessageContactDestroy(model->obj, subModId, kContactEdge, OBJ_NULL, -1);
        for (i = 0; i < sub->numVertex; ++i)
            PhysMessageContactDestroy(model->obj, subModId, kContactVertex, OBJ_NULL, -1);
    }
    sub->numFace = sub->numEdge = sub->numVertex = 0;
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

// ---------------------------------------------------------------------
// The objects' models: limits and controls (doors, doorphys.cpp).

static inline mxs_vector Cross(const mxs_vector &a, const mxs_vector &b)
{
    mxs_vector c = { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };

    return c;
}

// Rotation by angle (radians) about the unit axis, applied to v
// (mx_mk_rot_vec_mat and mx_mat_mul_vec in one).
static mxs_vector RotateAbout(const mxs_vector &axis, float angle, const mxs_vector &v)
{
    float c = cosf(angle), s = sinf(angle), d = Dot(axis, v);
    mxs_vector x = Cross(axis, v), r;

    r.x = v.x * c + x.x * s + axis.x * d * (1 - c);
    r.y = v.y * c + x.y * s + axis.y * d * (1 - c);
    r.z = v.z * c + x.z * s + axis.z * d * (1 - c);
    return r;
}

void PhysClearAngleLimits(sPhysObjModel *model)
{
    model->numAngleLimits = 0;
}

void PhysClearTransLimits(sPhysObjModel *model)
{
    model->numTransLimits = 0;
}

// Dromed.exe 0x00519D90 (cPhysModel::AddAngleLimit): the facing turned by
// degrees about its axis; the plane through that axis and the turned
// reference axis (z for turns about x and y, x for turns about z).
// Port: the facing is passed (1.37 turns the object there with ObjRotate
// for the call and back).
void PhysAddAngleLimit(sPhysObjModel *model, const mxs_angvec *facing, int axis, int degrees,
                       PhysLimitCallback callback)
{
    sPhysAngleLimit *limit;
    mxs_vector m[3], ref;

    if (model->numAngleLimits >= PHYS_MAX_LIMITS || axis < 0 || axis > 2)
        return;
    limit = &model->angleLimits[model->numAngleLimits++];
    limit->axis = axis;
    limit->ref = axis == 2 ? 0 : 2;
    limit->callback = callback;
    PhysAngToMat(facing, m);
    ref = RotateAbout(m[axis], degrees * (3.14159265f / 180.0f), m[limit->ref]);
    limit->normal = Cross(ref, m[axis]);
}

// Dromed.exe 0x00519A30 (cPhysModel::AddTransLimit): the plane through
// the limit facing the model's location; none when the model is there.
void PhysAddTransLimit(sPhysObjModel *model, const mxs_vector &limit, PhysLimitCallback callback)
{
    sPhysTransLimit *t;
    mxs_vector n = { model->pos.loc.vec.x - limit.x, model->pos.loc.vec.y - limit.y,
                     model->pos.loc.vec.z - limit.z };
    float mag2 = Dot(n, n), mag;

    if (model->numTransLimits >= PHYS_MAX_LIMITS || mag2 < 0.0001f)
        return;
    mag = sqrtf(mag2);
    t = &model->transLimits[model->numTransLimits++];
    t->normal.x = n.x / mag;
    t->normal.y = n.y / mag;
    t->normal.z = n.z / mag;
    t->d = Dot(t->normal, limit);
    t->callback = callback;
}

// cPhysModel::SetRotation, SetLocationVec: the model put there, its box,
// face cache and cells with it.
void PhysObjSetRotation(sPhysObjModel *model, const mxs_angvec *fac)
{
    model->pos.fac = *fac;
    model->obbCached = FALSE;
}

void PhysObjSetLocation(sPhysObjModel *model, const mxs_vector &loc)
{
    PhysSetLocation(&model->pos.loc, loc);
    model->obbCached = FALSE;
}

// cPhysCtrlData::SetControlRotationalVelocity, SetControlVelocity (rate
// 1: the velocity at once): the rotation and location controls end.
void PhysObjControlRotationalVelocity(sPhysObjModel *model, const mxs_vector &rotVel)
{
    model->ctrlType &= ~kPCT_RotControl;
    model->ctrlType |= kPCT_RotVelControl;
    model->ctrlRotVelocity = rotVel;
    PhysSetObjModelMoving(model, TRUE);
}

void PhysObjControlVelocity(sPhysObjModel *model, const mxs_vector &vel)
{
    model->ctrlType &= ~kPCT_LocControl;
    model->ctrlType |= kPCT_VelControl;
    model->ctrlVelocity = vel;
    PhysSetObjModelMoving(model, TRUE);
}

// The callbacks' StopControlVelocity and ControlLocation, ControlRotation
// and SetSleep: held where it is.
void PhysObjStopControl(sPhysObjModel *model)
{
    static const mxs_vector zero = { 0, 0, 0 };

    model->ctrlType &= ~(kPCT_VelControl | kPCT_RotVelControl);
    model->ctrlType |= kPCT_LocControl | kPCT_RotControl;
    model->ctrlVelocity = zero;
    model->ctrlRotVelocity = zero;
    model->velocity = zero;
    PhysSetObjModelMoving(model, FALSE);
}
