// Thief PPC: src\physics\phcore.cpp (Dromed.exe module phcore.obj), the
// physics frame, for the player's model (phmod.h):
//
//   PhysUpdate splits the game's time into frames of at most 80 ms;
//   PhysicsFrame: StartFrame, UpdateControls (velocity control),
//   UpdateDynamics (contacts become constraints, gravity and friction
//   change the velocity, the model computes where it ends up),
//   CheckTerrainCollisions (each submodel's move cast against the world
//   rep), ResolveCollisions (earliest first: move up to it, step up a
//   stair or stop the velocity into the surface and make a contact, then
//   the rest of the frame again), UpdatePositions.
//
// Most of these are static in the original, without symbols; their
// addresses are those of the code they are in where known. Objects,
// creatures, moving terrain, water, climbing and mantling are not here.

#include "phmod.h"

#include <math.h>
#include <string.h>

#include "objpos.h"
#include "physapi.h"
#include "playrobj.h"

// 0x0068xxxx kMaxFrameLen (physapi.cpp PhysInit: 80, phys_max_frame_len).
static int kMaxFrameLen = 80;
static long s_nAccumulated;

#define MAX_CLSNS 16
static sPhysClsn s_aClsns[MAX_CLSNS];
static int s_nClsns;

static inline float Dot(const mxs_vector &a, const mxs_vector &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline int IsZeroVector(const mxs_vector &v)
{
    return v.x == 0 && v.y == 0 && v.z == 0;
}

// cPhysClsns::Insert: kept sorted by time.
static void InsertClsn(const sPhysClsn *clsn)
{
    int i;

    if (s_nClsns == MAX_CLSNS)
        return;
    for (i = s_nClsns; i > 0 && clsn->t0 + clsn->dt <= s_aClsns[i - 1].t0 + s_aClsns[i - 1].dt; --i)
        s_aClsns[i] = s_aClsns[i - 1];
    s_aClsns[i] = *clsn;
    ++s_nClsns;
}

// Is the submodel over the contact's polygon (within 0.1 of its edges)?
static int SubModOnPoly(sPhysModel *model, int i, const sPhysFaceContact *face)
{
    const mxs_vector &p = model->sub[i].pos.loc.vec;
    int k;

    for (k = 0; k < face->numEdges; ++k) {
        if (Dot(face->edges[k].normal, p) - (face->edges[k].d + 0.1f) > 0.01f)
            return FALSE;
    }
    return TRUE;
}

// Dromed.exe 0x00505420: the submodel's contacts that still hold become
// constraints; the others go. The foot leaving its polygon looks 0.1
// along the old normal for the next one; with none left it leaves the
// ground.
static void ConstrainFromTerrain(sPhysModel *model, int i)
{
    sPhysSubModel *sub = &model->sub[i];
    int k;

    for (k = 0; k < sub->numFace;) {
        sPhysFaceContact *face = &sub->face[k];
        float distance = PhysTerrainDistance(model, i, face);
        int onPoly = SubModOnPoly(model, i, face), newContact = FALSE;

        if (distance < kBreakTerrainContactDist && onPoly) {
            PhysAddConstraint(model, i, face->plane.normal);
            ++k;
            continue;
        }
        if (!onPoly && i == PLAYER_FOOT) {
            Location start, end, hit;

            MakeHintedLocationFromVector(&start, &sub->pos.loc.vec, &sub->pos.loc);
            MakeLocationFromVector(&end, &start.vec);
            end.vec.x -= face->plane.normal.x * 0.1f;
            end.vec.y -= face->plane.normal.y * 0.1f;
            end.vec.z -= face->plane.normal.z * 0.1f;
            if (!PortalRaycast(&start, &end, &hit, 0)) {
                int cell = PortalRaycastCell, poly = PortalRaycastFindPolygon();

                if (cell != CELL_INVALID && poly != -1) {
                    int index = PhysCreateFaceContact(model, i, cell, poly);

                    if (index >= 0) {
                        PhysAddConstraint(model, i, sub->face[index].plane.normal);
                        PlayerMovementSetGroundObj(TRUE);
                        if (GetPlayerMode() != kPM_Stand && GetPlayerMode() != kPM_Crouch &&
                            GetPlayerMode() != kPM_Swim && GetPlayerMode() != kPM_Dead)
                            SetPlayerMode(kPM_Stand);
                        newContact = TRUE;
                    }
                }
            }
        }
        // The new contact went to the end of the list (or is this one
        // again, then it goes all the same); this one goes.
        PhysDestroyFaceContact(model, i, k);
        if (!newContact && i == PLAYER_FOOT && sub->numFace == 0)
            PlayerMovementLeaveGround();
    }
    for (k = 0; k < sub->numEdge;) {
        if (PhysEdgeDist(&sub->edge[k], sub->pos.loc.vec) - sub->radius < kBreakTerrainContactDist) {
            PhysAddConstraint(model, i, PhysEdgeNormal(&sub->edge[k], sub->pos.loc.vec));
            ++k;
        } else {
            memmove(&sub->edge[k], &sub->edge[k + 1], (sub->numEdge - k - 1) * sizeof(sub->edge[0]));
            --sub->numEdge;
        }
    }
    for (k = 0; k < sub->numVertex;) {
        mxs_vector d = { sub->pos.loc.vec.x - sub->vertex[k].point.x, sub->pos.loc.vec.y - sub->vertex[k].point.y,
                         sub->pos.loc.vec.z - sub->vertex[k].point.z };

        if (sqrtf(Dot(d, d)) - sub->radius < kBreakTerrainContactDist) {
            PhysAddConstraint(model, i, PhysVertexNormal(&sub->vertex[k], sub->pos.loc.vec));
            ++k;
        } else {
            memmove(&sub->vertex[k], &sub->vertex[k + 1], (sub->numVertex - k - 1) * sizeof(sub->vertex[0]));
            --sub->numVertex;
        }
    }
}

static void ConstrainAll(sPhysModel *model)
{
    int i;

    PhysClearConstraints(model);
    for (i = 0; i < model->numSubModels; ++i)
        ConstrainFromTerrain(model, i);
}

// UpdateModelTransDynamics (phcore.cpp): gravity and the controls'
// acceleration; without velocity control friction against the movement
// (stronger vertically), never reversing it.
static void UpdateModelTransDynamics(sPhysModel *model, int baseFriction, float frictionAmt, float dt)
{
    mxs_vector velocity = model->velocity, sum = model->acceleration, ideal, actual;

    UpdateChangedLocation(&model->pos.loc);
    model->baseFriction = 0;
    sum.x += kGravityDir.x * kGravityAmt * model->mass;
    sum.y += kGravityDir.y * kGravityAmt * model->mass;
    sum.z += kGravityDir.z * kGravityAmt * model->mass;
    ideal.x = velocity.x + sum.x * dt / model->mass;
    ideal.y = velocity.y + sum.y * dt / model->mass;
    ideal.z = velocity.z + sum.z * dt / model->mass;
    if (!model->ctrl.velControlled) {
        frictionAmt *= model->mass * kGravityAmt;
        if (!IsZeroVector(ideal)) {
            float len = sqrtf(Dot(ideal, ideal));
            mxs_vector friction = { -ideal.x / len * frictionAmt, -ideal.y / len * frictionAmt,
                                    -ideal.z / len * frictionAmt * 1.4f };

            if (baseFriction) {
                float drag = 50.0f * sqrtf(Dot(velocity, velocity)) / model->mass;

                if (drag > 10)
                    drag = 10;
                else if (drag < 0.25f)
                    drag = 0.25f;
                friction.x *= drag;
                friction.y *= drag;
                friction.z *= drag;
            }
            sum.x += friction.x;
            sum.y += friction.y;
            sum.z += friction.z;
        }
        actual.x = velocity.x + sum.x * dt / model->mass;
        actual.y = velocity.y + sum.y * dt / model->mass;
        actual.z = velocity.z + sum.z * dt / model->mass;
        if (Dot(actual, ideal) < 0)
            actual.x = actual.y = actual.z = 0;
    } else
        actual = ideal;
    model->acceleration = sum;
    model->velocity = actual;
}

// UpdateModelDynamics (phcore.cpp)
static void UpdateModelDynamics(sPhysModel *model, float dt)
{
    float friction;
    int baseFriction = PhysGetFriction(model, &friction);

    if (!model->frozen)
        UpdateModelTransDynamics(model, baseFriction, friction, dt);
    PhysApplyConstraints(model, &model->velocity);
}

static void UpdateModelControls(sPhysModel *model)
{
    if (model->ctrl.velControlled)
        PhysCtrlControlVelocity(model);
}

static void ZeroAcceleration(sPhysModel *model)
{
    model->acceleration.x = model->acceleration.y = model->acceleration.z = 0;
}

static void CheckModelTerrainCollisions(sPhysModel *model, float t0, float dt)
{
    sPhysClsn clsn;
    int i;

    for (i = 0; i < model->numSubModels; ++i) {
        if (PhysCheckTerrainCollision(model, i, t0, dt, &clsn))
            InsertClsn(&clsn);
    }
}

// Dromed.exe 0x00506750
void PhysEmergencyStop(sPhysModel *model, int subModId)
{
    int i;

    if (model->sub[subModId].springTension > 0.0f) {
        sPhysSubModel *sub = &model->sub[subModId];

        sub->velocity.x = sub->velocity.y = sub->velocity.z = 0;
        sub->pos.end.vec = sub->pos.loc.vec;
        return;
    }
    model->velocity.x = model->velocity.y = model->velocity.z = 0;
    ZeroAcceleration(model);
    model->frozen = TRUE;
    model->pos.end.vec = model->pos.loc.vec;
    for (i = 0; i < model->numSubModels; ++i) {
        model->sub[i].velocity = model->velocity;
        model->sub[i].pos.end.vec = model->sub[i].pos.loc.vec;
    }
}

// IntegrateToCollision (phcore.cpp): the model moves on to the time of
// the collision, backed up to 90 % (not at all when it already touches
// the surface it moves into).
static void IntegrateToCollision(sPhysModel *model, const sPhysClsn *clsn, float backup)
{
    float d = Dot(clsn->normal, clsn->loc), modelTime = model->currentTime, time;
    mxs_vector v;
    int i;

    if (Dot(clsn->normal, model->velocity) < 0 && Dot(clsn->normal, model->sub[clsn->subModId].pos.loc.vec) - d < 0.001f)
        backup = 0;
    time = clsn->t0 + clsn->dt - modelTime;
    if (time <= 0.0f)
        return;
    v.x = model->pos.loc.vec.x + model->velocity.x * time * backup;
    v.y = model->pos.loc.vec.y + model->velocity.y * time * backup;
    v.z = model->pos.loc.vec.z + model->velocity.z * time * backup;
    PhysSetLocation(&model->pos.loc, v);
    for (i = 0; i < model->numSubModels; ++i) {
        sPhysSubModel *sub = &model->sub[i];

        if (sub->type == kPMT_Point && i == clsn->subModId) {
            v.x = (float)(sub->pos.loc.vec.x + ((double)clsn->loc.x - sub->pos.loc.vec.x) * backup);
            v.y = (float)(sub->pos.loc.vec.y + ((double)clsn->loc.y - sub->pos.loc.vec.y) * backup);
            v.z = (float)(sub->pos.loc.vec.z + ((double)clsn->loc.z - sub->pos.loc.vec.z) * backup);
        } else {
            v.x = sub->pos.loc.vec.x + sub->velocity.x * time * backup;
            v.y = sub->pos.loc.vec.y + sub->velocity.y * time * backup;
            v.z = sub->pos.loc.vec.z + sub->velocity.z * time * backup;
        }
        PhysSetLocation(&sub->pos.loc, v);
    }
    model->currentTime = clsn->t0 + clsn->dt;
}

// CheckStep (phcore.cpp): the player's foot, knee or shin against a steep
// wall. Up 2 from the foot, a little forward along its velocity, down 4:
// a floor there (at least 0.3 higher) lifts the player onto it, unless
// the spheres would then hit something.
static int CheckStep(sPhysModel *model, const sPhysClsn *clsn)
{
    const float stepUp = 0.02f, kMinZDelta = 0.3f;
    sPhysSubModel *foot = &model->sub[PLAYER_FOOT];
    mxs_vector movement = foot->velocity, newPos;
    Location startLoc, endLoc, hitLoc;
    sPhysClsn dummy;
    float zDelta;
    int cell, poly, i, index;

    (void)clsn;
    MakeHintedLocationFromVector(&startLoc, &foot->pos.loc.vec, &foot->pos.loc);
    MakeHintedLocationFromVector(&endLoc, &startLoc.vec, &startLoc);
    endLoc.vec.z += 2.0f;
    if (!PortalRaycast(&startLoc, &endLoc, &hitLoc, 0))
        return FALSE;
    MakeHintedLocationFromVector(&startLoc, &endLoc.vec, &startLoc);
    endLoc.vec.x += movement.x * 0.01f;
    endLoc.vec.y += movement.y * 0.01f;
    endLoc.vec.z += movement.z * 0.01f;
    if (!PortalRaycast(&startLoc, &endLoc, &hitLoc, 0))
        return FALSE;
    MakeHintedLocationFromVector(&startLoc, &endLoc.vec, &startLoc);
    endLoc.vec.z -= 4.0f;
    SetHintFromLocation(&endLoc, &startLoc);
    if (PortalRaycast(&startLoc, &endLoc, &hitLoc, 0))
        return FALSE;
    cell = PortalRaycastCell;
    poly = PortalRaycastFindPolygon();
    zDelta = hitLoc.vec.z - foot->pos.loc.vec.z;
    if (zDelta < kMinZDelta)
        zDelta = kMinZDelta;
    zDelta += stepUp;
    newPos = model->pos.loc.vec;
    newPos.z += zDelta;
    for (i = 0; i < model->numSubModels; ++i) {
        sPhysSubModel *sub = &model->sub[i];

        sub->pos.end.vec = sub->pos.loc.vec;
        if (sub->springTension <= 0)
            sub->pos.end.vec.z += zDelta;
        sub->pos.end.cell = CELL_INVALID;
        sub->pos.end.hint = HintFromLocation(&sub->pos.loc);
    }
    for (i = 0; i < model->numSubModels; ++i) {
        if (model->sub[i].type == kPMT_Sphere && PhysCheckTerrainCollision(model, i, 0, 1, &dummy))
            return FALSE;
    }
    PhysSetLocation(&model->pos.loc, newPos);
    for (i = 0; i < model->numSubModels; ++i)
        PhysSetLocation(&model->sub[i].pos.loc, model->sub[i].pos.end.vec);
    if (cell != CELL_INVALID && poly != -1) {
        PhysDestroyAllTerrainContacts(model, PLAYER_KNEE);
        PhysDestroyAllTerrainContacts(model, PLAYER_SHIN);
        PhysDestroyAllTerrainContacts(model, PLAYER_FOOT);
        index = PhysCreateFaceContact(model, PLAYER_FOOT, cell, poly);
        (void)index;
        PlayerMovementSetGroundObj(TRUE);
        if (GetPlayerMode() != kPM_Stand && GetPlayerMode() != kPM_Crouch && GetPlayerMode() != kPM_Swim &&
            GetPlayerMode() != kPM_Dead)
            SetPlayerMode(kPM_Stand);
    }
    return TRUE;
}

// BounceObject (phcore.cpp): the velocity's part into the surface goes,
// bounced back by the elasticity.
static void BounceObject(mxs_vector *velocity, float modelElasticity, const mxs_vector &normal, float elasticity)
{
    float dampen = modelElasticity * elasticity, dp = Dot(*velocity, normal);

    if (dp > 0)
        return;
    velocity->x -= normal.x * dp * (1.0f + dampen);
    velocity->y -= normal.y * dp * (1.0f + dampen);
    velocity->z -= normal.z * dp * (1.0f + dampen);
}

// CheckTerrainContact (phcore.cpp, three forms): slow enough into the
// surface (always, for the player who does not bounce), the submodel gets
// a contact. The foot's lands the player.
static int CheckTerrainContact(sPhysModel *model, const sPhysClsn *clsn, const mxs_vector &velocity)
{
    int i = clsn->subModId;
    float dp = Dot(velocity, clsn->normal) * model->elasticity;

    if (model->ctrl.velControlled && Dot(model->ctrl.velocity, clsn->normal) < 0.0f)
        dp = 0.0f;
    if (fabsf(dp) >= kBreakTerrainContactVel && model->sub[i].springTension <= 0)
        return FALSE;
    switch (clsn->type) {
    case kPC_TerrainFace:
        PhysCreateFaceContact(model, i, clsn->cell, clsn->poly);
        if (i == PLAYER_FOOT && !PlayerMovementOnGround()) {
            if (GetPlayerMode() == kPM_Jump || (model->velocity.z < -15.0f && GetPlayerMode() != kPM_Swim)) {
                PlayerMovementLandOnGround();
                if (GetPlayerMode() != kPM_Dead)
                    SetPlayerMode(kPM_Stand);
            } else {
                if (GetPlayerMode() != kPM_Stand && GetPlayerMode() != kPM_Crouch && GetPlayerMode() != kPM_Swim &&
                    GetPlayerMode() != kPM_Dead)
                    SetPlayerMode(kPM_Stand);
                PlayerMovementSetGroundObj(TRUE);
            }
        }
        break;
    case kPC_TerrainEdge:
        if (model->sub[i].type == kPMT_Point)
            PhysDestroyAllTerrainContacts(model, i);
        PhysCreateEdgeContact(model, i, clsn->edgeStart, clsn->edgeEnd);
        break;
    case kPC_TerrainVertex:
        if (model->sub[i].type == kPMT_Point)
            PhysDestroyAllTerrainContacts(model, i);
        PhysCreateVertexContact(model, i, clsn->vertex);
        break;
    }
    return TRUE;
}

// ResolveBounce (phcore.cpp), terrain: a contact, the velocity (the
// head's own on its spring) stopped against the surface, and the model's
// end of the frame anew.
static void ResolveBounce(sPhysModel *model, const sPhysClsn *clsn, float dt)
{
    sPhysSubModel *sub = &model->sub[clsn->subModId];
    mxs_vector *velocity = sub->springTension > 0.01f ? &sub->velocity : &model->velocity;
    mxs_vector normal = clsn->normal;

    if (CheckTerrainContact(model, clsn, *velocity))
        ConstrainAll(model);
    if (clsn->type == kPC_TerrainEdge) {
        sPhysEdgeContact edge = { clsn->edgeStart, clsn->edgeEnd };

        normal = PhysEdgeNormal(&edge, sub->pos.loc.vec);
    } else if (clsn->type == kPC_TerrainVertex) {
        sPhysVertexContact vertex = { clsn->vertex };

        normal = PhysVertexNormal(&vertex, sub->pos.loc.vec);
    }
    BounceObject(velocity, model->elasticity, normal, kTerrainBounce);
    PhysUpdateModel(model, dt - (clsn->t0 + clsn->dt));
}

// PostCollisionUpdate (phcore.cpp): the rest of the frame from the
// collision on, with new collision checks.
static void PostCollisionUpdate(sPhysModel *model, float t0, float dt)
{
    s_nClsns = 0;  // RemoveObjectCollisions: all of the model's
    ++model->collisionCount;
    ZeroAcceleration(model);
    ConstrainAll(model);
    UpdateModelControls(model);
    UpdateModelDynamics(model, dt);
    PhysUpdateModel(model, dt);
    CheckModelTerrainCollisions(model, t0, dt);
}

// ResolveCollision (phcore.cpp), terrain collisions of the player.
static void ResolveCollision(sPhysModel *model, const sPhysClsn *clsn, float dt)
{
    float time = clsn->t0 + clsn->dt;

    IntegrateToCollision(model, clsn, 0.9f);
    if (clsn->type == kPC_TerrainFace && fabsf(clsn->normal.z) < 0.4f &&
        (clsn->subModId == PLAYER_FOOT || clsn->subModId == PLAYER_SHIN || clsn->subModId == PLAYER_KNEE) &&
        CheckStep(model, clsn)) {
        PostCollisionUpdate(model, time, dt - time);
        return;
    }
    ResolveBounce(model, clsn, dt);
    PostCollisionUpdate(model, time, dt - time);
}

static void ResolveCollisions(float dt)
{
    while (s_nClsns > 0) {
        sPhysClsn clsn = s_aClsns[0];

        memmove(&s_aClsns[0], &s_aClsns[1], (s_nClsns - 1) * sizeof(s_aClsns[0]));
        --s_nClsns;
        if (clsn.dt > 0)
            ResolveCollision(g_pPlayerModel, &clsn, dt);
    }
}

static void StartFrame(sPhysModel *model)
{
    model->frozen = FALSE;
    ZeroAcceleration(model);
    model->collisionCount = 0;
    model->currentTime = 0;
}

// UpdatePositions (phcore.cpp): the model goes to its end location, 0.01
// short to keep the spherecaster's epsilon; the submodels with it, the
// head on its spring to its own end.
static void UpdatePositions(sPhysModel *model)
{
    mxs_vector move = { model->pos.end.vec.x - model->pos.loc.vec.x, model->pos.end.vec.y - model->pos.loc.vec.y,
                        model->pos.end.vec.z - model->pos.loc.vec.z };
    mxs_vector backup = { 0, 0, 0 }, v;
    float len = sqrtf(Dot(move, move));
    int i;

    if (len > 0.0f) {
        float b = (len < 0.01f ? len : 0.01f) / len;

        backup.x = -move.x * b;
        backup.y = -move.y * b;
        backup.z = -move.z * b;
    }
    v.x = model->pos.loc.vec.x + move.x + backup.x;
    v.y = model->pos.loc.vec.y + move.y + backup.y;
    v.z = model->pos.loc.vec.z + move.z + backup.z;
    PhysSetLocation(&model->pos.loc, v);
    model->pos.end.vec = v;
    for (i = 0; i < model->numSubModels; ++i) {
        sPhysSubModel *sub = &model->sub[i];

        v = sub->pos.end.vec;
        if (sub->springTension == 0.0f) {
            v.x += backup.x;
            v.y += backup.y;
            v.z += backup.z;
        }
        PhysSetLocation(&sub->pos.loc, v);
    }
    model->currentTime = 0;
    // The model's object follows it (1.37 updates the position property of
    // every moved model's object). Port: the one model is the player's;
    // its facing is the body's heading.
    if (gPlayerObj != OBJ_NULL) {
        mxs_angvec fac;

        PhysGetModRotation(gPlayerObj, &fac);
        ObjPosUpdate(gPlayerObj, &model->pos.loc.vec, &fac);
    }
}

// PhysicsFrame (phcore.cpp, Dromed.exe 0x0050B750)
static void PhysicsFrame(float dt)
{
    sPhysModel *model = g_pPlayerModel;

    if (model == NULL)
        return;
    StartFrame(model);
    UpdateModelControls(model);
    ConstrainAll(model);
    UpdateModelDynamics(model, dt);
    PhysUpdateModel(model, dt);
    s_nClsns = 0;
    CheckModelTerrainCollisions(model, 0, dt);
    ResolveCollisions(dt);
    UpdatePositions(model);
}

// Dromed.exe 0x0050B6B0: whole 80 ms frames while more has passed (the
// rest waits for the next call), else one frame of what there is.
void PhysUpdate(long dtMsec)
{
    if (dtMsec == 0)
        return;
    s_nAccumulated += dtMsec;
    if (s_nAccumulated > kMaxFrameLen) {
        do {
            PhysicsFrame(kMaxFrameLen * 0.001f);
            s_nAccumulated -= kMaxFrameLen;
        } while (s_nAccumulated > kMaxFrameLen);
        return;
    }
    PhysicsFrame(s_nAccumulated * 0.001f);
    s_nAccumulated = 0;
}
