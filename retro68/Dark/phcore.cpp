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
// The objects' models (phmod.h sPhysObjModel, PHYS_SYSTEM) take part on
// the player's side only: the player's submodels are checked against the
// OBBs and spheres in the world rep cells around him (the ref system,
// phref.cpp), a collision stops or bounces the player and makes an
// object contact, and the contacts become constraints like the
// terrain's. Of the objects only doors move (MoveObjModels: their
// velocity controls and limits, doorphys.cpp); the other objects'
// dynamics and pushing are critical path step 4.3.
//
// Most of these are static in the original, without symbols; their
// addresses are those of the code they are in where known. Moving
// terrain, water, climbing, mantling and stepping onto objects are not
// here.

#include "phmod.h"

#include <math.h>
#include <string.h>

#include "doorphys.h"
#include "objpos.h"
#include "physapi.h"
#include "playrobj.h"
#include "thief_platform.h"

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

static inline int IsLocControlled(const sPhysObjModel *m)
{
    return (m->ctrlType & kPCT_LocControl) != 0;
}

static inline int IsRotControlled(const sPhysObjModel *m)
{
    return (m->ctrlType & kPCT_RotControl) != 0;
}

// SubModOnPoly with grow_poly for an object's face: the edges moved out
// by a sphere's radius (0.1 for a point).
static int SubModOnObjFace(const sPhysModel *model, int i, const sPhysFaceContact *face)
{
    const sPhysSubModel *sub = &model->sub[i];
    float grow = sub->type == kPMT_Sphere ? sub->radius : 0.1f;
    int k;

    for (k = 0; k < face->numEdges; ++k) {
        if (Dot(face->edges[k].normal, sub->pos.loc.vec) - (face->edges[k].d + grow) > 0.01f)
            return FALSE;
    }
    return TRUE;
}

// Dromed.exe 0x00505BC0 (ConstrainFromObjects), the player's side: a
// contact farther than 0.2 from the object (a door's 0.6) or off its face
// goes; the others constrain the player where the object cannot be
// pushed: a location- and rotation-controlled OBB (all of Thief's crates,
// furniture and closed doors) or creature the submodel, a door, moving
// terrain or a pressure plate the whole model. Climbing is left out.
static void ConstrainFromObjects(sPhysModel *model, int i)
{
    sPhysSubModel *sub = &model->sub[i];
    int k;

    for (k = 0; k < sub->numObj;) {
        sPhysObjModel *m2 = sub->obj[k].model;
        int j = sub->obj[k].subModId, onModel = TRUE;
        mxs_vector normal;
        float distance, maxDistance;

        if (m2->type[0] == kPMT_OBB) {
            sPhysFaceContact face;

            PhysMakeOBBFaceContact(&face, m2, j);
            onModel = SubModOnObjFace(model, i, &face);
        }
        distance = PhysGetObjsNorm(model, i, m2, j, &normal);
        maxDistance = m2->flags & kPMF_Door ? kBreakObjectContactDist * 3 : kBreakObjectContactDist;
        if (distance > maxDistance || !onModel) {
            PhysDestroyObjectContact(model, i, k);
            continue;
        }
        if (m2->type[0] == kPMT_OBB) {
            if (IsLocControlled(m2) && IsRotControlled(m2))
                PhysAddConstraint(model, i, normal);
            else if ((IsLocControlled(m2) && j == 2) || (m2->flags & (kPMF_Door | kPMF_MovingTerrain | kPMF_PressurePlate)))
                PhysAddConstraint(model, normal);
        } else if (m2->type[j] == kPMT_SphereHat && j == 1)
            PhysAddConstraint(model, normal);
        else if (IsLocControlled(m2) && !(m2->flags & kPMF_Rope))
            PhysAddConstraint(model, i, normal);
        else if ((IsLocControlled(m2) || (m2->ctrlType & kPCT_VelControl)) && IsRotControlled(m2))
            PhysAddConstraint(model, i, normal);
        ++k;
    }
}

static void ConstrainAll(sPhysModel *model)
{
    int i;

    PhysClearConstraints(model);
    for (i = 0; i < model->numSubModels; ++i) {
        ConstrainFromObjects(model, i);
        ConstrainFromTerrain(model, i);
    }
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

// Port: the objects' models near the player in this frame, from the ref
// system's lists of the cells the player's box reaches (his move widened
// by kNearMargin: what is left of the frame after a collision, a step
// up, starts from there). 1.37 walks the player's own refs, updated with
// each move.
#define MAX_NEAR_MODELS 64
#define kNearMargin 2.5f
static sPhysObjModel *s_apNear[MAX_NEAR_MODELS];
static int s_nNear;
static ulong s_nSeenStamp;

// CheckModelObjectCollisions' choice of models (0x00507FB0): an active
// model of another object, not a rope against a door nor (port) a rope
// at all (climbing: step 4.4), whose collision type bounces or reports.
static void FindNearModels(sPhysModel *model)
{
    mxs_vector bmin, bmax;
    Location seed;
    int cells[64], numCells, c, n, k, type, i;

    s_nNear = 0;
    if (gPlayerObj == OBJ_NULL || g_nPhysObjModels == 0)
        return;
    ObjGetCollisionType(gPlayerObj, &type);
    if (!(type & (COLLISION_BOUNCE | COLLISION_NORESULT)))
        return;
    bmin = bmax = model->sub[0].pos.loc.vec;
    for (i = 0; i < model->numSubModels; ++i) {
        const sPhysSubModel *sub = &model->sub[i];
        const mxs_vector *p[2] = { &sub->pos.loc.vec, &sub->pos.end.vec };

        for (k = 0; k < 2; ++k) {
            float r = sub->radius + kNearMargin;

            if (p[k]->x - r < bmin.x) bmin.x = p[k]->x - r;
            if (p[k]->y - r < bmin.y) bmin.y = p[k]->y - r;
            if (p[k]->z - r < bmin.z) bmin.z = p[k]->z - r;
            if (p[k]->x + r > bmax.x) bmax.x = p[k]->x + r;
            if (p[k]->y + r > bmax.y) bmax.y = p[k]->y + r;
            if (p[k]->z + r > bmax.z) bmax.z = p[k]->z + r;
        }
    }
    seed = model->pos.loc;
    if (CellFromLoc(&seed) == CELL_INVALID)
        return;
    numCells = PhysRefCellsOfBox(bmin, bmax, &seed, cells, 64);
    if (++s_nSeenStamp == 0)
        s_nSeenStamp = 1;
    for (c = 0; c < numCells; ++c) {
        sPhysObjModel *const *refs;

        n = PhysRefsInCell(cells[c], &refs);
        for (k = 0; k < n && s_nNear < MAX_NEAR_MODELS; ++k) {
            sPhysObjModel *m2 = refs[k];

            if (m2->seen == s_nSeenStamp)
                continue;
            m2->seen = s_nSeenStamp;
            if (!m2->active || m2->obj == gPlayerObj || (m2->flags & (kPMF_Player | kPMF_Rope)))
                continue;
            if (m2->bmax.x < bmin.x || m2->bmin.x > bmax.x || m2->bmax.y < bmin.y || m2->bmin.y > bmax.y ||
                m2->bmax.z < bmin.z || m2->bmin.z > bmax.z)
                continue;
            ObjGetCollisionType(m2->obj, &type);
            if (type & (COLLISION_BOUNCE | COLLISION_NORESULT))
                s_apNear[s_nNear++] = m2;
        }
    }
}

// Dromed.exe 0x00507530 (CheckSphereVsOBB): the submodel's move against
// the box's six face planes (moved out by its radius): outside one for
// the whole move, no collision; else it enters at the latest entry
// time, if that comes before the earliest exit. An edge trigger also
// reports leaving (its side as -(side + 1)).
static int CheckSphereVsOBB(sPhysModel *model, int i, sPhysObjModel *m2, float t0, float dt, sPhysClsn *clsn)
{
    sPhysSubModel *sub = &model->sub[i];
    float radius = sub->radius + kSphereVsOBBEpsilon, insideEpsilon = m2->edgeTrigger ? 0.01f : 0.0f;
    float maxEntry = -1000000.0f, minExit = 1000000.0f, time;
    mxs_vector normals[6];
    float constants[6];
    int bestSide = -1, worstSide = -1, k;

    if (model->sub[0].type == kPMT_Point && m2->climbableSides > 0)
        return FALSE;
    if (i == 1 && sub->type == kPMT_SphereHat)
        return FALSE;
    PhysOBBGetNormals(m2, normals);
    PhysOBBGetConstants(m2, normals, constants);
    for (k = 0; k < 6; ++k) {
        float d = constants[k] + radius;
        float startDist = Dot(normals[k], sub->pos.loc.vec) - d;
        float endDist = Dot(normals[k], sub->pos.end.vec) - d;

        if (startDist <= insideEpsilon && endDist <= insideEpsilon)
            continue;
        if (startDist > -insideEpsilon && endDist > -insideEpsilon)
            return FALSE;
        time = startDist / (startDist - endDist);
        if (startDist < 0.0f) {
            if (time < minExit) {
                minExit = time;
                worstSide = k;
            }
        } else if (time > maxEntry) {
            maxEntry = time;
            bestSide = k;
        }
    }
    if (bestSide != -1 && maxEntry < 1.0f && minExit > maxEntry)
        time = maxEntry;
    else if (worstSide != -1 && bestSide == -1 && m2->edgeTrigger) {
        time = minExit;
        bestSide = -(worstSide + 1);
    } else
        return FALSE;
    memset(clsn, 0, sizeof(*clsn));
    clsn->type = kPC_OBBObject;
    clsn->t0 = t0;
    clsn->dt = dt * time;
    clsn->subModId = i;
    clsn->loc.x = sub->pos.loc.vec.x + sub->velocity.x * clsn->dt;
    clsn->loc.y = sub->pos.loc.vec.y + sub->velocity.y * clsn->dt;
    clsn->loc.z = sub->pos.loc.vec.z + sub->velocity.z * clsn->dt;
    clsn->clsnPt = clsn->loc;
    clsn->cell = clsn->poly = -1;
    clsn->model2 = m2;
    clsn->subModId2 = bestSide;
    clsn->loc2 = m2->pos.loc.vec;
    return TRUE;
}

// Dromed.exe 0x00506950 (CheckSphereVsSphere): the submodel's move
// against the object's sphere (standing still) coming within both radii
// while they close in.
static int CheckSphereVsSphere(sPhysModel *model, int i, sPhysObjModel *m2, int j, float t0, float dt,
                               sPhysClsn *clsn)
{
    sPhysSubModel *sub = &model->sub[i];
    const mxs_vector &loc2 = m2->subLoc[j];
    mxs_vector movement = { sub->pos.end.vec.x - sub->pos.loc.vec.x, sub->pos.end.vec.y - sub->pos.loc.vec.y,
                            sub->pos.end.vec.z - sub->pos.loc.vec.z };
    mxs_vector relPos = { sub->pos.loc.vec.x - loc2.x, sub->pos.loc.vec.y - loc2.y, sub->pos.loc.vec.z - loc2.z };
    mxs_vector velocity;
    float time;

    if ((i == 1 && sub->type == kPMT_SphereHat) || (j == 1 && m2->type[j] == kPMT_SphereHat))
        return FALSE; // CheckSphereVsSphereHat: no sphere hats in Thief's files
    if (dt <= 0.0f)
        return FALSE;
    velocity.x = movement.x / dt;
    velocity.y = movement.y / dt;
    velocity.z = movement.z / dt;
    if (!PhysSolveLnPtDistVec(sub->pos.loc.vec, movement, loc2, sub->radius + m2->radius[j], dt, &time) ||
        time > dt || time <= 0.0f || Dot(velocity, relPos) > -0.01f)
        return FALSE;
    memset(clsn, 0, sizeof(*clsn));
    clsn->type = m2->flags & kPMF_NonMoveable ? kPC_StationaryObject : kPC_MoveableObject;
    clsn->t0 = t0;
    clsn->dt = time;
    clsn->subModId = i;
    clsn->loc.x = sub->pos.loc.vec.x + velocity.x * time;
    clsn->loc.y = sub->pos.loc.vec.y + velocity.y * time;
    clsn->loc.z = sub->pos.loc.vec.z + velocity.z * time;
    clsn->clsnPt = clsn->loc;
    clsn->cell = clsn->poly = -1;
    clsn->model2 = m2;
    clsn->subModId2 = j;
    clsn->loc2 = loc2;
    return TRUE;
}

// Dromed.exe 0x00507BF0 (CheckSubModelCollisions): the submodel against
// each near model (an OBB once, a sphere model's submodels each unless
// already in contact); more than kMaxFrameCollisions in the frame stop
// the player. FALSE when it stopped.
static int CheckSubModelCollisions(sPhysModel *model, int i, float t0, float dt)
{
    sPhysSubModel *sub = &model->sub[i];
    sPhysClsn clsn;
    int n, j, k, hit;

    for (n = s_nNear - 1; n >= 0; --n) {
        sPhysObjModel *m2 = s_apNear[n];
        int numSub = m2->type[0] == kPMT_OBB ? 1 : m2->numSubModels;

        for (j = 0; j < numSub; ++j) {
            if (m2->type[0] == kPMT_OBB)
                hit = CheckSphereVsOBB(model, i, m2, t0, dt, &clsn);
            else {
                for (k = 0; k < sub->numObj; ++k) {
                    if (sub->obj[k].model == m2 && sub->obj[k].subModId == j)
                        break;
                }
                hit = k == sub->numObj && CheckSphereVsSphere(model, i, m2, j, t0, dt, &clsn);
            }
            if (!hit)
                continue;
            if (model->collisionCount > kMaxFrameCollisions) {
                PhysEmergencyStop(model, i);
                return FALSE;
            }
            InsertClsn(&clsn);
        }
    }
    return TRUE;
}

// Dromed.exe 0x00507FB0 (CheckModelObjectCollisions), the player's model
// against the near models (FindNearModels).
static void CheckModelObjectCollisions(sPhysModel *model, float t0, float dt)
{
    int i;

    for (i = 0; i < model->numSubModels && s_nNear > 0; ++i) {
        if (!CheckSubModelCollisions(model, i, t0, dt))
            return;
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
    default:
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
    CheckModelObjectCollisions(model, t0, dt);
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

static inline int PlayerModeLands(void)
{
    ePlayerMode mode = GetPlayerMode();

    return mode != kPM_Stand && mode != kPM_Crouch && mode != kPM_Swim && mode != kPM_Dead;
}

// CheckSphereOBBContact (phcore.cpp): slow enough into the face (always
// for the player, who does not bounce) and near enough, the submodel gets
// a contact with it; the foot's first contact lands the player. Climbing
// (CheckClimb) is left out.
static void CheckSphereOBBContact(sPhysModel *model, int i, sPhysObjModel *m2, int side, const sPhysFaceContact *face)
{
    sPhysSubModel *sub = &model->sub[i];
    float dp = Dot(sub->velocity, face->plane.normal) * model->elasticity * m2->elasticity;
    float maxDistance = m2->flags & kPMF_Door ? kBreakObjectContactDist * 3 : kBreakObjectContactDist;
    mxs_vector normal;
    float distance = PhysGetObjsNorm(model, i, m2, side, &normal);

    if (m2->flags & kPMF_MovingTerrain)
        dp = 0.0f;
    if (model->ctrl.velControlled && Dot(model->ctrl.velocity, normal) < 0.0f)
        dp = 0.0f;
    if (fabsf(dp) < kBreakObjectContactVel && distance < maxDistance) {
        int noContacts = !PhysInObjectContact(model) && !PhysInTerrainContact(model);

        PhysCreateObjectContact(model, i, m2, side);
        if (i == PLAYER_FOOT && noContacts)
            PlayerMovementLandOnGround();
        if (PlayerModeLands())
            SetPlayerMode(kPM_Stand);
    }
}

// Dromed.exe 0x0050A570 (BounceSphereOBB), the sphere's side: its velocity
// into the face goes, with a small elastic part (2 %) of a one-dimensional
// exchange against the box (200 when it is location-controlled and still);
// moving terrain carries it. The box's own new velocity is not kept: the
// objects do not move yet.
static void BounceSphereOBB(sPhysModel *model, int i, sPhysObjModel *m2, const sPhysFaceContact *face)
{
    sPhysSubModel *sub = &model->sub[i];
    const mxs_vector &normal = face->plane.normal;
    mxs_vector vel1, bvel1, result;
    float dp1, mass1, mass2, len;
    int k;

    if (m2->flags & kPMF_MovingTerrain) {
        // Its velocity, zero while it stands still.
        mxs_vector zero = { 0, 0, 0 };

        model->velocity = zero;
        for (k = 0; k < model->numSubModels; ++k)
            model->sub[k].velocity = zero;
        return;
    }
    dp1 = Dot(sub->velocity, normal);
    vel1.x = normal.x * dp1;
    vel1.y = normal.y * dp1;
    vel1.z = normal.z * dp1;
    bvel1.x = -vel1.x;
    bvel1.y = -vel1.y;
    bvel1.z = -vel1.z;
    len = sqrtf(Dot(bvel1, bvel1));
    if (len > 0.0f) {
        bvel1.x /= len;
        bvel1.y /= len;
        bvel1.z /= len;
    }
    if (Dot(vel1, vel1) > kBreakAllObjectContactVel)
        PhysDestroyAllObjectContacts(model, i);
    mass1 = model->mass;
    mass2 = IsLocControlled(m2) ? 200.0f : m2->mass;
    result = sub->velocity;
    PhysRemNormComp(&result, bvel1);
    result.x += vel1.x * (mass1 - mass2) / (mass1 + mass2) * 0.02f;
    result.y += vel1.y * (mass1 - mass2) / (mass1 + mass2) * 0.02f;
    result.z += vel1.z * (mass1 - mass2) / (mass1 + mass2) * 0.02f;
    model->velocity = result;
    sub->velocity = result;
}

// CheckSpheresContact (phcore.cpp), the player against an object's sphere:
// slow enough, a contact. A rope's would be dropped again (no ropes here).
static void CheckSpheresContact(sPhysModel *model, int i, sPhysObjModel *m2, int j)
{
    sPhysSubModel *sub = &model->sub[i];
    mxs_vector normal = { sub->pos.loc.vec.x - m2->subLoc[j].x, sub->pos.loc.vec.y - m2->subLoc[j].y,
                          sub->pos.loc.vec.z - m2->subLoc[j].z };
    float len = sqrtf(Dot(normal, normal)), dp;

    if (len > 0.0f) {
        normal.x /= len;
        normal.y /= len;
        normal.z /= len;
    }
    dp = Dot(sub->velocity, normal) * model->elasticity * m2->elasticity;
    if (model->ctrl.velControlled && Dot(model->ctrl.velocity, normal) < 0.0f)
        dp = 0.0f;
    if (fabsf(dp) < kBreakObjectContactVel) {
        PhysCreateObjectContact(model, i, m2, j);
        if (i == PLAYER_FOOT && PlayerModeLands())
            SetPlayerMode(kPM_Stand);
    }
}

// Dromed.exe 0x0050A010 (BounceSpheres), the player's side: along the line
// between the centres half of a one-dimensional elastic exchange (an
// object that cannot be pushed counts 1000 and stands still).
static void BounceSpheres(sPhysModel *model, const sPhysClsn *clsn)
{
    sPhysSubModel *sub = &model->sub[clsn->subModId];
    sPhysObjModel *m2 = clsn->model2;
    mxs_vector normal = { clsn->loc.x - clsn->loc2.x, clsn->loc.y - clsn->loc2.y, clsn->loc.z - clsn->loc2.z };
    mxs_vector vel1, bvel1, result;
    float len = sqrtf(Dot(normal, normal)), dp1, mass1 = model->mass, mass2;

    if (len > 0.0f) {
        normal.x /= len;
        normal.y /= len;
        normal.z /= len;
    }
    mass2 = IsLocControlled(m2) ? 1000.0f : m2->mass;
    dp1 = Dot(sub->velocity, normal);
    vel1.x = normal.x * dp1;
    vel1.y = normal.y * dp1;
    vel1.z = normal.z * dp1;
    bvel1.x = -vel1.x;
    bvel1.y = -vel1.y;
    bvel1.z = -vel1.z;
    len = sqrtf(Dot(bvel1, bvel1));
    if (len > 0.0f) {
        bvel1.x /= len;
        bvel1.y /= len;
        bvel1.z /= len;
    }
    if (Dot(vel1, vel1) > kBreakAllObjectContactVel)
        PhysDestroyAllObjectContacts(model, clsn->subModId);
    result = sub->velocity;
    PhysRemNormComp(&result, bvel1);
    result.x += vel1.x * (mass1 - mass2) / (mass1 + mass2) * 0.5f;
    result.y += vel1.y * (mass1 - mass2) / (mass1 + mass2) * 0.5f;
    result.z += vel1.z * (mass1 - mass2) / (mass1 + mass2) * 0.5f;
    model->velocity = result;
}

// Dromed.exe 0x0050AD10 (DetermineCollisionResult), for objects: an edge
// trigger or a collision type with COLLISION_NORESULT on either side
// does nothing, the rest bounces. The collision's events and the
// scripts' message (CollideEvent, PhysMessageCollision) are left out.
static int CollisionBounces(const sPhysClsn *clsn)
{
    int test = CollideTest(gPlayerObj, clsn->model2->obj);

    if (clsn->model2->type[0] == kPMT_OBB && clsn->model2->edgeTrigger)
        return FALSE;
    if (((test >> CF_US_SHF) | (test >> CF_THEM_SHF)) & COLLISION_NORESULT)
        return FALSE;
    return TRUE;
}

// ResolveCollision (phcore.cpp), the player against an object: up to the
// collision (all the way for an edge trigger); a climbable OBB under the
// foot, knee or shin does nothing (stepping onto an OBB, CheckStep with
// RayOBBCollideCheck, is left out); a bounce makes the contact and stops
// the velocity into the object, and the rest of the frame runs again. A
// stationary sphere (kPC_StationaryObject) has no bounce in 1.37.
static void ResolveObjectCollision(sPhysModel *model, const sPhysClsn *clsn, float dt)
{
    float time = clsn->t0 + clsn->dt;
    sPhysObjModel *m2 = clsn->model2;
    int bounce;

    IntegrateToCollision(model, clsn, m2->type[0] == kPMT_OBB && m2->edgeTrigger ? 1.0f : 0.9f);
    bounce = CollisionBounces(clsn);
    if (m2->type[0] == kPMT_OBB && m2->climbableSides != 0 &&
        (clsn->subModId == PLAYER_FOOT || clsn->subModId == PLAYER_SHIN || clsn->subModId == PLAYER_KNEE))
        bounce = FALSE;
    if (!bounce)
        return;
    switch (clsn->type) {
    case kPC_OBBObject: {
        sPhysFaceContact face;

        PhysMakeOBBFaceContact(&face, m2, clsn->subModId2);
        CheckSphereOBBContact(model, clsn->subModId, m2, clsn->subModId2, &face);
        BounceSphereOBB(model, clsn->subModId, m2, &face);
        PhysUpdateModel(model, dt - time);
        break;
    }
    case kPC_MoveableObject:
        CheckSpheresContact(model, clsn->subModId, m2, clsn->subModId2);
        BounceSpheres(model, clsn);
        PhysUpdateModel(model, dt - time);
        break;
    default:
        return;
    }
    PostCollisionUpdate(model, time, dt - time);
}

static void ResolveCollisions(float dt)
{
    while (s_nClsns > 0) {
        sPhysClsn clsn = s_aClsns[0];

        memmove(&s_aClsns[0], &s_aClsns[1], (s_nClsns - 1) * sizeof(s_aClsns[0]));
        --s_nClsns;
        if (clsn.dt <= 0)
            continue;
        if (clsn.type & kPC_Object)
            ResolveObjectCollision(g_pPlayerModel, &clsn, dt);
        else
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

// ---------------------------------------------------------------------
// The objects' models that move: doors on their velocity controls.

#define MAX_MOVING_MODELS 32
static sPhysObjModel *s_apMoving[MAX_MOVING_MODELS];
static int s_nMoving;

void PhysSetObjModelMoving(sPhysObjModel *model, int moving)
{
    int i;

    if (moving == model->moving)
        return;
    if (moving) {
        if (s_nMoving == MAX_MOVING_MODELS) {
            ThiefLogAlways("physics: more than %d moving models, obj %ld stays", MAX_MOVING_MODELS, (long)model->obj);
            return;
        }
        s_apMoving[s_nMoving++] = model;
        model->moving = TRUE;
        return;
    }
    model->moving = FALSE;
    for (i = 0; i < s_nMoving; ++i) {
        if (s_apMoving[i] == model) {
            s_apMoving[i] = s_apMoving[--s_nMoving];
            break;
        }
    }
}

// Port: the list is the mission's (its models go with
// PhysModelsDestroyAll).
void PhysClearMovingModels(void)
{
    int i;

    for (i = 0; i < s_nMoving; ++i)
        s_apMoving[i]->moving = FALSE;
    s_nMoving = 0;
}

static mxs_vector MatVec(const mxs_vector m[3], const mxs_vector &v)
{
    mxs_vector r = { m[0].x * v.x + m[1].x * v.y + m[2].x * v.z, m[0].y * v.x + m[1].y * v.y + m[2].y * v.z,
                     m[0].z * v.x + m[1].z * v.y + m[2].z * v.z };

    return r;
}

// The door's push against the player (1.37: the player's contact with a
// turning or moving model, phcore.cpp; a door whose push mass is below
// the player's stops, DoorPhysAbort). Port: one of the player's
// submodels inside the box at the door's new place stops it.
static int ModelHitsPlayer(const sPhysObjModel *m, const mxs_vector &loc, const mxs_vector r[3])
{
    const sPhysModel *player = g_pPlayerModel;
    mxs_vector c = MatVec(r, m->obbOffset);
    float half[3] = { m->edgeLen.x / 2, m->edgeLen.y / 2, m->edgeLen.z / 2 };
    int i, k;

    if (player == NULL || m->type[0] != kPMT_OBB)
        return FALSE;
    c.x += loc.x;
    c.y += loc.y;
    c.z += loc.z;
    for (i = 0; i < player->numSubModels; ++i) {
        const sPhysSubModel *sub = &player->sub[i];
        mxs_vector d = { sub->pos.loc.vec.x - c.x, sub->pos.loc.vec.y - c.y, sub->pos.loc.vec.z - c.z };
        float dist2 = 0, radius = sub->radius - 0.01f;
        int inside = TRUE;

        for (k = 0; k < 3; ++k) {
            float out = fabsf(Dot(d, r[k])) - half[k];

            if (out > 0) {
                dist2 += out * out;
                inside = FALSE;
            }
        }
        if (sub->type == kPMT_Sphere && radius > 0 ? dist2 < radius * radius : inside)
            return TRUE;
    }
    return FALSE;
}

// cPhysModel::UpdateModel for a controlled object model, then
// CheckAngleLimits (Dromed.exe 0x00519E90) and CheckTransLimits
// (0x00519C00): the frame's turn about the centre of gravity (location
// minus facing·cog stays), the move by the control velocity; a limit
// plane the reference axis or the location crosses calls its callback,
// which puts a door at its end and takes its velocity controls (the
// frame's move is then not applied).
static void MoveObjModel(sPhysObjModel *m, float dt)
{
    mxs_vector r[3], rn[3], loc = m->pos.loc.vec;
    mxs_angvec fac = m->pos.fac;
    int i, stopped = FALSE;

    PhysAngToMat(&m->pos.fac, r);
    rn[0] = r[0];
    rn[1] = r[1];
    rn[2] = r[2];
    if (m->ctrlType & kPCT_RotVelControl) {
        const mxs_vector &w = m->ctrlRotVelocity;
        float mag = sqrtf(Dot(w, w));

        if (mag > 0.000001f) {
            mxs_vector axis = { w.x / mag, w.y / mag, w.z / mag }, pivot, arm;
            float a = mag * dt, ca = cosf(a), sa = sinf(a);

            // mx_mk_rot_vec_mat · facing
            for (i = 0; i < 3; ++i) {
                const mxs_vector &v = r[i];
                float d = Dot(axis, v);
                mxs_vector x = { axis.y * v.z - axis.z * v.y, axis.z * v.x - axis.x * v.z,
                                 axis.x * v.y - axis.y * v.x };

                rn[i].x = v.x * ca + x.x * sa + axis.x * d * (1 - ca);
                rn[i].y = v.y * ca + x.y * sa + axis.y * d * (1 - ca);
                rn[i].z = v.z * ca + x.z * sa + axis.z * d * (1 - ca);
            }
            PhysMatToAng(rn, &fac);
            PhysAngToMat(&fac, rn);
            arm = MatVec(r, m->cog);
            pivot.x = loc.x - arm.x;
            pivot.y = loc.y - arm.y;
            pivot.z = loc.z - arm.z;
            arm = MatVec(rn, m->cog);
            loc.x = pivot.x + arm.x;
            loc.y = pivot.y + arm.y;
            loc.z = pivot.z + arm.z;
        }
    }
    if (m->ctrlType & kPCT_VelControl) {
        loc.x += m->ctrlVelocity.x * dt;
        loc.y += m->ctrlVelocity.y * dt;
        loc.z += m->ctrlVelocity.z * dt;
    }
    if ((m->flags & kPMF_Door) && ModelHitsPlayer(m, loc, rn)) {
        DoorPhysAbort(m->obj);
        PhysSetObjModelMoving(m, FALSE);
        return;
    }
    for (i = 0; i < m->numAngleLimits && !stopped; ++i) {
        const sPhysAngleLimit *l = &m->angleLimits[i];
        float before = Dot(l->normal, r[l->ref]), after = Dot(l->normal, rn[l->ref]);

        if (before * after < 0 || after == 0) {
            l->callback(m->obj);
            stopped = !(m->ctrlType & kPCT_RotVelControl);
        }
    }
    for (i = 0; i < m->numTransLimits && !stopped; ++i) {
        const sPhysTransLimit *l = &m->transLimits[i];
        float dist = Dot(l->normal, loc) - l->d;

        if (dist < 0 && l->callback(m->obj)) {
            stopped = !(m->ctrlType & kPCT_VelControl);
            loc.x -= l->normal.x * dist;
            loc.y -= l->normal.y * dist;
            loc.z -= l->normal.z * dist;
        }
    }
    if (!stopped) {
        PhysObjSetRotation(m, &fac);
        PhysObjSetLocation(m, loc);
        ObjPosUpdate(m->obj, &m->pos.loc.vec, &m->pos.fac);
    }
    PhysRefUpdate(m);
}

static void MoveObjModels(float dt)
{
    sPhysObjModel *moving[MAX_MOVING_MODELS];
    int i, n = s_nMoving;

    // The callbacks take models off the list.
    memcpy(moving, s_apMoving, n * sizeof(moving[0]));
    for (i = 0; i < n; ++i) {
        if (moving[i]->moving)
            MoveObjModel(moving[i], dt);
    }
}

// PhysicsFrame (phcore.cpp, Dromed.exe 0x0050B750). Port: the moving
// object models first.
static void PhysicsFrame(float dt)
{
    sPhysModel *model = g_pPlayerModel;

    MoveObjModels(dt);
    if (model == NULL)
        return;
    StartFrame(model);
    UpdateModelControls(model);
    ConstrainAll(model);
    UpdateModelDynamics(model, dt);
    PhysUpdateModel(model, dt);
    s_nClsns = 0;
    CheckModelTerrainCollisions(model, 0, dt);
    FindNearModels(model);
    CheckModelObjectCollisions(model, 0, dt);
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
