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
// The objects' models (phmod.h sPhysObjModel, PHYS_SYSTEM): the moving
// model's submodels are checked against the OBBs and spheres in the world
// rep cells around it (the ref system, phref.cpp), a collision bounces
// both and makes an object contact, and the contacts become constraints
// like the terrain's. Doors move by their velocity controls and limits
// (MoveObjModels, doorphys.cpp). A sphere or point model that is woken
// (a velocity, a push, a bounce, a launch) is simulated like the player's
// on a sPhysModel of its own (sPhysObjModel::dyn) through the same frame:
// gravity, friction, terrain and object collisions with their bounce by
// the elasticity, the pushes of the models in contact
// (UpdateObjectContacts); it falls asleep again (SetSleep) when it stands
// still on the ground, and asleep it costs nothing per frame. Port: the
// models resolve their collisions one after the other (the objects, then
// the player) instead of 1.37's one sorted list of all, the contacts are
// kept on the moving model's side, and the objects do not turn
// (rotational dynamics, rest axes: no tumbling).
//
// Climbing and mantling (phclimb.cpp) hook in here: no gravity while
// climbing or mantling, the climbing constraints, the contacts that start
// a climb or a mantle, a collision ending a mantle, the mantle's states
// after each model update, the player stepping onto low OBBs.
//
// Most of these are static in the original, without symbols; their
// addresses are those of the code they are in where known. Moving
// terrain and water are not here.

#include "phmod.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "doorphys.h"
#include "phmsg.h"
#include "objpos.h"
#include "physapi.h"
#include "playrobj.h"
#include "thief_platform.h"

// 0x0068xxxx kMaxFrameLen (physapi.cpp PhysInit: 80, phys_max_frame_len).
static int kMaxFrameLen = 80;
static long s_nAccumulated;

// Port: the test hook's trace of one object (PortDebug.cpp phystrace).
static ObjID s_traceObj;
static float s_traceTime;
static int s_nTraceLines;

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
    int k, isPlayer = PhysIsPlayerModel(model);

    for (k = 0; k < sub->numFace;) {
        sPhysFaceContact *face = &sub->face[k];
        float distance = PhysTerrainDistance(model, i, face);
        int onPoly = SubModOnPoly(model, i, face), newContact = FALSE;

        if (distance < kBreakTerrainContactDist && onPoly) {
            PhysAddConstraint(model, i, face->plane.normal);
            ++k;
            continue;
        }
        if (!onPoly && i == PLAYER_FOOT && isPlayer) {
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
        if (!newContact && i == PLAYER_FOOT && isPlayer && sub->numFace == 0)
            PlayerMovementLeaveGround();
    }
    for (k = 0; k < sub->numEdge;) {
        if (PhysEdgeDist(&sub->edge[k], sub->pos.loc.vec) - sub->radius < kBreakTerrainContactDist) {
            PhysAddConstraint(model, i, PhysEdgeNormal(&sub->edge[k], sub->pos.loc.vec));
            ++k;
        } else {
            memmove(&sub->edge[k], &sub->edge[k + 1], (sub->numEdge - k - 1) * sizeof(sub->edge[0]));
            --sub->numEdge;
            PhysMessageContactDestroy(model->obj, i, kContactEdge, OBJ_NULL, -1);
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
            PhysMessageContactDestroy(model->obj, i, kContactVertex, OBJ_NULL, -1);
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

// Dromed.exe 0x00505BC0 (ConstrainFromObjects): a contact farther than
// 0.2 from the object (a door's 0.6) or off its face goes. An object's
// other contacts all constrain its submodel (unless one of the two is
// moving terrain or a pressure plate); the player is constrained where
// the object cannot be pushed: a location- and rotation-controlled OBB
// (all of Thief's crates, furniture and closed doors) or creature the
// submodel, a door, moving terrain or a pressure plate the whole model.
// A contact with a door, moving terrain, a pressure plate or a model
// that moves keeps the model awake (AllowedToSleep). The contacts with
// the object climbed neither go nor constrain; the climbing constraints
// follow (ConstrainClimbing). A rope has none.
static void ConstrainClimbing(sPhysModel *model);

static void ConstrainFromObjects(sPhysModel *model, int i)
{
    sPhysSubModel *sub = &model->sub[i];
    int k;

    if (model->objModel != NULL && (model->objModel->flags & kPMF_Rope))
        return;
    for (k = 0; k < sub->numObj;) {
        sPhysObjModel *m2 = sub->obj[k].model;
        int j = sub->obj[k].subModId, onModel = TRUE;
        mxs_vector normal;
        float distance, maxDistance;

        if (model->climbingObj != OBJ_NULL && m2->obj == model->climbingObj) {
            ++k;
            continue;
        }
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
        if (m2->flags & (kPMF_PressurePlate | kPMF_MovingTerrain | kPMF_Door)) {
            model->allowedToSleep = FALSE;
        } else if (m2->awake && m2->dyn != NULL) {
            const mxs_vector &v2 = m2->dyn->velocity;

            if (Dot(v2, v2) > 0.0001f)
                model->allowedToSleep = FALSE;
        }
        if (!PhysIsPlayerModel(model)) {
            if (!(m2->flags & (kPMF_PressurePlate | kPMF_MovingTerrain)))
                PhysAddConstraint(model, i, normal);
        } else if (m2->type[0] == kPMT_OBB) {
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
    if (model->climbingObj != OBJ_NULL)
        ConstrainClimbing(model);
}

void PhysConstrainFromObjects(sPhysModel *model, int subModId)
{
    ConstrainFromObjects(model, subModId);
}

// ConstrainFromObjects' climbing part (Dromed.exe 0x00505BC0), model-wide
// constraints: on a rope both ways across its segment (the model moves
// only along it); on an OBB, with the body in front of a side (farther
// than 2: the player lets go, BreakClimb), a side that is not climbable
// keeps the model from moving away from it; one climbable side in front
// holds him to it both ways, two (at an edge) the edge's normal
// weighted by the distances.
static void ConstrainClimbing(sPhysModel *model)
{
    sPhysObjModel *m2 = PhysModelsGet(model->climbingObj);
    mxs_vector n;

    if (m2 == NULL)
        return;
    if (PhysIsRopeClimbing(model)) {
        int node = model->ropeSegment;
        mxs_vector seg;
        float len;

        if (node < 1 || node >= m2->numSubModels)
            return;
        seg.x = m2->subLoc[node - 1].x - m2->subLoc[node].x;
        seg.y = m2->subLoc[node - 1].y - m2->subLoc[node].y;
        seg.z = m2->subLoc[node - 1].z - m2->subLoc[node].z;
        len = sqrtf(Dot(seg, seg));
        if (len <= 0.0f)
            return;
        seg.x /= len;
        seg.y /= len;
        seg.z /= len;
        // seg × unit x, seg × unit y, each both ways.
        n.x = 0;
        n.y = seg.z;
        n.z = -seg.y;
        PhysAddConstraint(model, n);
        n.y = -n.y;
        n.z = -n.z;
        PhysAddConstraint(model, n);
        n.x = -seg.z;
        n.y = 0;
        n.z = seg.x;
        PhysAddConstraint(model, n);
        n.x = -n.x;
        n.z = -n.z;
        PhysAddConstraint(model, n);
        return;
    }
    if (m2->type[0] == kPMT_OBB && PhysIsPlayerModel(model)) {
        mxs_vector normals[6];
        float constants[6], dist[6];
        const mxs_vector &body = model->sub[PLAYER_BODY].pos.loc.vec;
        int inFront = 0, climbable = 0, side, first = -1, second = -1;

        PhysOBBGetNormals(m2, normals);
        PhysOBBGetConstants(m2, normals, constants);
        for (side = 0; side < 6; ++side) {
            dist[side] = Dot(body, normals[side]) - constants[side];
            if (dist[side] > 0.0f) {
                inFront |= 1 << side;
                if (!(m2->climbableSides & (1 << side)))
                    PhysAddConstraint(model, normals[(side + 3) % 6]);
                else
                    ++climbable;
            }
            if (dist[side] > 2.0f) {
                BreakClimb(model, FALSE, FALSE);
                return;
            }
        }
        if (climbable == 1) {
            for (side = 0; side < 6 && !(inFront & (1 << side)); ++side)
                ;
            if (side == 6 || !(m2->climbableSides & (1 << side)))
                return;
            PhysAddConstraint(model, normals[side]);
            PhysAddConstraint(model, normals[(side + 3) % 6]);
        } else if (climbable == 2) {
            float len;

            for (side = 0; side < 6; ++side) {
                if (inFront & (1 << side)) {
                    if (first == -1)
                        first = side;
                    else
                        second = side;
                }
            }
            n.x = normals[first].x * dist[first] + normals[second].x * dist[second];
            n.y = normals[first].y * dist[first] + normals[second].y * dist[second];
            n.z = normals[first].z * dist[first] + normals[second].z * dist[second];
            len = sqrtf(Dot(n, n));
            if (len <= 0.0f)
                return;
            n.x /= len;
            n.y /= len;
            n.z /= len;
            PhysAddConstraint(model, n);
            n.x = -n.x;
            n.y = -n.y;
            n.z = -n.z;
            PhysAddConstraint(model, n);
        }
    }
}

static void ConstrainAll(sPhysModel *model)
{
    int i;

    PhysClearConstraints(model);
    model->allowedToSleep = TRUE;
    for (i = 0; i < model->numSubModels; ++i) {
        ConstrainFromObjects(model, i);
        ConstrainFromTerrain(model, i);
    }
}

// UpdateModelTransDynamics (phcore.cpp, Dromed.exe 0x0050D670): gravity
// (the model's share of it; none while climbing or mantling) and the
// controls' acceleration; without velocity control (or mantling)
// friction against the movement (stronger vertically), never reversing
// it.
static void UpdateModelTransDynamics(sPhysModel *model, int baseFriction, float frictionAmt, float dt)
{
    mxs_vector velocity = model->velocity, sum = model->acceleration, ideal, actual;

    UpdateChangedLocation(&model->pos.loc);
    model->baseFriction = 0;
    if (model->climbingObj == OBJ_NULL && !PhysModelIsMantling(model)) {
        sum.x += kGravityDir.x * kGravityAmt * model->mass * model->gravity;
        sum.y += kGravityDir.y * kGravityAmt * model->mass * model->gravity;
        sum.z += kGravityDir.z * kGravityAmt * model->mass * model->gravity;
    }
    ideal.x = velocity.x + sum.x * dt / model->mass;
    ideal.y = velocity.y + sum.y * dt / model->mass;
    ideal.z = velocity.z + sum.z * dt / model->mass;
    if (!model->ctrl.velControlled || PhysModelIsMantling(model)) {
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

// UpdateModelDynamics (phcore.cpp). The rest of UpdateModelRotDynamics:
// a model without rest axes or an OBB is at rest; otherwise on the ground
// with friction (port: a sphere does not turn onto a rest axis,
// AdjustForRestAxes), in the air not.
static void UpdateModelDynamics(sPhysModel *model, float dt)
{
    float friction;
    int baseFriction = PhysGetFriction(model, &friction);

    if (!model->frozen)
        UpdateModelTransDynamics(model, baseFriction, friction, dt);
    PhysApplyConstraints(model, &model->velocity);
    if (model->objModel != NULL) {
        if (model->objModel->restAxes == 0)
            model->atRest = TRUE;
        else
            model->atRest = friction > 0 && PhysObjOnGround(model);
    }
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

// Port: the objects' models near the moving model in this frame, from the
// ref system's lists of the cells its box reaches (its move widened by
// kNearMargin: what is left of the frame after a collision, a step up,
// starts from there). 1.37 walks the model's own refs, updated with each
// move.
#define MAX_NEAR_MODELS 64
#define kNearMargin 2.5f
static sPhysObjModel *s_apNear[MAX_NEAR_MODELS];
static int s_nNear;
static ulong s_nSeenStamp;

// CheckModelObjectCollisions' choice of models (0x00507FB0): an active
// model of another object, not a rope against a door nor one passed
// through (a rope jumped off, PhysObjModelPassThru), whose collision type
// bounces or reports.
static void FindNearModels(sPhysModel *model)
{
    mxs_vector bmin, bmax;
    Location seed;
    int cells[64], numCells, c, n, k, type, i;

    s_nNear = 0;
    if (model->obj == OBJ_NULL || g_nPhysObjModels == 0)
        return;
    ObjGetCollisionType(model->obj, &type);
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
            if (!m2->active || m2 == model->objModel || m2->obj == model->obj || m2->obj == gPlayerObj ||
                (m2->flags & kPMF_Player) || PhysObjModelPassThru(m2) ||
                ((m2->flags & kPMF_Rope) && model->objModel != NULL && (model->objModel->flags & kPMF_Door)))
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
// the model. FALSE when it stopped.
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

// Dromed.exe 0x00507FB0 (CheckModelObjectCollisions), the moving model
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

// Dromed.exe 0x0050AAC0 (RayOBBCollideCheck): the ray from start to end
// against the box's six face planes: outside a plane all the way (beyond
// 0.0001 at both ends) misses; else it enters at the latest crossing from
// outside (that face is the side hit) and leaves at the earliest from
// inside. FALSE (as 1.37's 0) when it hits: *hit and *side then.
static int RayOBBCollideCheck(sPhysObjModel *m2, const mxs_vector &start, const mxs_vector &end, mxs_vector *hit,
                              int *side)
{
    mxs_vector normals[6];
    float constants[6], entry = -1000000.0f, exit = 1000000.0f;
    int k, hitSide = -1;

    PhysOBBGetNormals(m2, normals);
    PhysOBBGetConstants(m2, normals, constants);
    for (k = 0; k < 6; ++k) {
        float d1 = Dot(normals[k], start) - constants[k], d2 = Dot(normals[k], end) - constants[k], t;

        if (d1 <= 0.0001f && d2 <= 0.0001f)
            continue;
        if (d1 >= -0.0001f && d2 >= -0.0001f)
            return TRUE;
        t = d1 / (d1 - d2);
        if (d1 >= 0.0f) {
            if (t > entry) {
                entry = t;
                hitSide = k;
            }
        } else if (t < exit)
            exit = t;
    }
    if (hitSide == -1 || entry >= 1.0f || entry >= exit)
        return TRUE;
    hit->x = start.x + (end.x - start.x) * entry;
    hit->y = start.y + (end.y - start.y) * entry;
    hit->z = start.z + (end.z - start.z) * entry;
    *side = hitSide;
    return FALSE;
}

// One of CheckStep's casts: against the world rep, or (m2) only that OBB.
// TRUE when nothing is hit.
static int StepCast(Location *start, Location *end, Location *hit, sPhysObjModel *m2, int *side)
{
    if (m2 == NULL)
        return PortalRaycast(start, end, hit, 0);
    return RayOBBCollideCheck(m2, start->vec, end->vec, &hit->vec, side);
}

// CheckStep (phcore.cpp, Dromed.exe 0x00510510): the player's foot, knee
// or shin against a steep wall or (m2) the side of an OBB that is not
// climbable. Up 2 from the foot, a little forward along its velocity,
// down 4 (against the world rep, or that OBB only): a floor there (at
// least 0.3 higher) lifts the player onto it, unless the spheres would
// then hit the world. A climb ends; the foot stands on the polygon or the
// box's side hit (an object contact).
static int CheckStep(sPhysModel *model, const sPhysClsn *clsn, sPhysObjModel *m2)
{
    const float stepUp = 0.02f, kMinZDelta = 0.3f;
    sPhysSubModel *foot = &model->sub[PLAYER_FOOT];
    mxs_vector movement = foot->velocity, newPos;
    Location startLoc, endLoc, hitLoc;
    sPhysClsn dummy;
    float zDelta;
    int cell = CELL_INVALID, poly = -1, side = -1, i, index;

    (void)clsn;
    MakeHintedLocationFromVector(&startLoc, &foot->pos.loc.vec, &foot->pos.loc);
    MakeHintedLocationFromVector(&endLoc, &startLoc.vec, &startLoc);
    endLoc.vec.z += 2.0f;
    if (!StepCast(&startLoc, &endLoc, &hitLoc, m2, &side)) {
        return FALSE;
    }
    MakeHintedLocationFromVector(&startLoc, &endLoc.vec, &startLoc);
    endLoc.vec.x += movement.x * 0.01f;
    endLoc.vec.y += movement.y * 0.01f;
    endLoc.vec.z += movement.z * 0.01f;
    if (!StepCast(&startLoc, &endLoc, &hitLoc, m2, &side)) {
        return FALSE;
    }
    MakeHintedLocationFromVector(&startLoc, &endLoc.vec, &startLoc);
    endLoc.vec.z -= 4.0f;
    SetHintFromLocation(&endLoc, &startLoc);
    if (StepCast(&startLoc, &endLoc, &hitLoc, m2, &side)) {
        return FALSE;
    }
    if (m2 == NULL) {
        cell = PortalRaycastCell;
        poly = PortalRaycastFindPolygon();
    }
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
        if (model->sub[i].type == kPMT_Sphere && PhysCheckTerrainCollision(model, i, 0, 1, &dummy)) {
            return FALSE;
        }
    }
    PhysSetLocation(&model->pos.loc, newPos);
    for (i = 0; i < model->numSubModels; ++i)
        PhysSetLocation(&model->sub[i].pos.loc, model->sub[i].pos.end.vec);
    BreakClimb(model, FALSE, FALSE);
    if (m2 != NULL) {
        ThiefLog("phys: steps onto obj %d (side %d) by %.2f to %.2f %.2f %.2f", (int)m2->obj, side, zDelta,
                 newPos.x, newPos.y, newPos.z);
        PhysCreateObjectContact(model, PLAYER_FOOT, m2, side);
        PlayerMovementSetGroundObj(TRUE);
        if (GetPlayerMode() != kPM_Stand && GetPlayerMode() != kPM_Crouch && GetPlayerMode() != kPM_Swim)
            SetPlayerMode(kPM_Stand);
        // 1.37 wakes the box's contacts (WakeUpContacts of its model);
        // the port's OBBs do not sleep or wake.
        return TRUE;
    }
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

// CheckTerrainContact (phcore.cpp, three forms, Dromed.exe 0x00511DE0,
// 0x00512080 and the vertex's): slow enough into the surface (always,
// for the player who does not bounce), the submodel gets a contact. The
// foot's lands the player and ends a climb. The model's first contact
// with a wall or overhang (a face less steep than 45° up, an edge or
// vertex facing down) checks for a ledge to mantle (CheckMantle: the
// player holding jump; water would not).
static int CheckTerrainContact(sPhysModel *model, const sPhysClsn *clsn, const mxs_vector &velocity)
{
    int i = clsn->subModId, noContacts;
    float dp = Dot(velocity, clsn->normal) * model->elasticity;

    if (model->ctrl.velControlled && Dot(model->ctrl.velocity, clsn->normal) < 0.0f)
        dp = 0.0f;
    if (fabsf(dp) >= kBreakTerrainContactVel && model->sub[i].springTension <= 0)
        return FALSE;
    noContacts = !PhysInTerrainContact(model) && !PhysInObjectContact(model);
    switch (clsn->type) {
    case kPC_TerrainFace:
        PhysCreateFaceContact(model, i, clsn->cell, clsn->poly);
        if (i == PLAYER_FOOT && PhysIsPlayerModel(model))
            BreakClimb(model, FALSE, FALSE);
        if (i == PLAYER_FOOT && PhysIsPlayerModel(model) && !PlayerMovementOnGround()) {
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
        if (noContacts && clsn->normal.z < 0.7071f)
            CheckMantle(model);
        break;
    case kPC_TerrainEdge: {
        sPhysEdgeContact edge = { clsn->edgeStart, clsn->edgeEnd };

        if (model->sub[i].type == kPMT_Point)
            PhysDestroyAllTerrainContacts(model, i);
        PhysCreateEdgeContact(model, i, clsn->edgeStart, clsn->edgeEnd);
        if (noContacts && PhysEdgeNormal(&edge, model->sub[i].pos.loc.vec).z < 0.0f)
            CheckMantle(model);
        break;
    }
    case kPC_TerrainVertex: {
        sPhysVertexContact vertex = { clsn->vertex };

        if (model->sub[i].type == kPMT_Point)
            PhysDestroyAllTerrainContacts(model, i);
        PhysCreateVertexContact(model, i, clsn->vertex);
        if (noContacts && PhysVertexNormal(&vertex, model->sub[i].pos.loc.vec).z < 0.0f)
            CheckMantle(model);
        break;
    }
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

// The collision's message to the scripts (DetermineCollisionResult's
// PhysMessageCollision, Dromed.exe 0x0050AD10): the energy into the
// surface; a reply Nothing (or NonPhys, Slay: not carried out) stops the
// bounce. TRUE: bounce.
static int TerrainCollisionMessage(sPhysModel *model, const sPhysClsn *clsn)
{
    int reply1, reply2;
    float dot;

    if (PhysNumSubscriptions() == 0)
        return TRUE;
    dot = Dot(model->sub[clsn->subModId].velocity, clsn->normal);
    dot = 0.5f * model->mass * dot * dot;
    PhysMessageCollision(model->obj, clsn->subModId, kCollTerrain, OBJ_NULL, 0, clsn->normal, dot, clsn->clsnPt,
                         &reply1, &reply2);
    return reply1 == kPM_StatusQuo || reply1 == kPM_Bounce;
}

// A collision while mantling ends the mantle (ResolveCollision). Port:
// the frame's other collisions go with it (BreakMantle put the model
// down where it is).
static void StopMantle(sPhysModel *model)
{
    BreakMantle(model);
    s_nClsns = 0;
}

// ResolveCollision (phcore.cpp, Dromed.exe 0x0050EFF0), terrain
// collisions: a mantle stops; the player steps up a stair (CheckStep),
// the others bounce.
static void ResolveCollision(sPhysModel *model, const sPhysClsn *clsn, float dt)
{
    float time = clsn->t0 + clsn->dt;

    IntegrateToCollision(model, clsn, 0.9f);
    if (!TerrainCollisionMessage(model, clsn)) {
        PostCollisionUpdate(model, time, dt - time);
        return;
    }
    if (PhysModelIsMantling(model)) {
        StopMantle(model);
        return;
    }
    if (PhysIsPlayerModel(model) && clsn->type == kPC_TerrainFace && fabsf(clsn->normal.z) < 0.4f &&
        (clsn->subModId == PLAYER_FOOT || clsn->subModId == PLAYER_SHIN || clsn->subModId == PLAYER_KNEE) &&
        CheckStep(model, clsn, NULL)) {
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

// ---------------------------------------------------------------------
// The objects' simulations (sPhysObjModel::dyn) and the awake list.

#define MAX_AWAKE_MODELS 32
static sPhysObjModel *s_apAwake[MAX_AWAKE_MODELS];
static int s_nAwake;

int PhysIsPlayerModel(const sPhysModel *model)
{
    return model->objModel == NULL;
}

int PhysNumAwakeObjModels(void)
{
    return s_nAwake;
}

// Port: the models that move by their dynamics here: one sphere or point
// model of up to five submodels, with a mass; not a creature, rope, door,
// moving terrain, pressure plate or location-controlled model (they move
// by their controls, MoveObjModels, or not at all).
static int CanSimulate(const sPhysObjModel *m)
{
    if (m->numSubModels < 1 || m->numSubModels > PHYS_MAX_SUBMODELS || m->mass <= 0.0f || !m->active)
        return FALSE;
    if (m->type[0] != kPMT_Sphere && m->type[0] != kPMT_Point)
        return FALSE;
    if (m->flags & (kPMF_Player | kPMF_Creature | kPMF_Rope | kPMF_Door | kPMF_MovingTerrain | kPMF_PressurePlate))
        return FALSE;
    return !IsLocControlled(m) && m->obj != gPlayerObj;
}

// The simulation made from the saved model: its location, submodels at
// their offsets in the world, velocity, mass, elasticity, friction and
// gravity.
static sPhysModel *MakeDyn(sPhysObjModel *m)
{
    sPhysModel *d = (sPhysModel *)calloc(1, sizeof(sPhysModel));
    int i;

    if (d == NULL)
        return NULL;
    d->obj = m->obj;
    d->objModel = m;
    d->gravity = m->gravity;
    d->mass = m->mass;
    d->elasticity = m->elasticity;
    d->density = m->density;
    d->baseFriction = m->baseFriction;
    d->ctrl.velocityRate = 1.0f;
    d->ropeSegment = -1;
    d->velocity = m->velocity;
    d->numSubModels = m->numSubModels;
    d->pos.loc.cell = d->pos.loc.hint = CELL_INVALID;
    PhysSetLocation(&d->pos.loc, m->pos.loc.vec);
    d->pos.target = d->pos.end = d->pos.loc;
    for (i = 0; i < d->numSubModels; ++i) {
        sPhysSubModel *sub = &d->sub[i];

        sub->type = m->type[i];
        sub->radius = m->radius[i];
        sub->offset.x = m->subLoc[i].x - m->pos.loc.vec.x;
        sub->offset.y = m->subLoc[i].y - m->pos.loc.vec.y;
        sub->offset.z = m->subLoc[i].z - m->pos.loc.vec.z;
        sub->velocity = d->velocity;
        sub->pos.loc.cell = sub->pos.loc.hint = CELL_INVALID;
        PhysSetLocation(&sub->pos.loc, m->subLoc[i]);
        sub->pos.target = sub->pos.end = sub->pos.loc;
    }
    return d;
}

static void RemoveAwake(sPhysObjModel *m)
{
    int i;

    m->awake = FALSE;
    for (i = 0; i < s_nAwake; ++i) {
        if (s_apAwake[i] == m) {
            memmove(&s_apAwake[i], &s_apAwake[i + 1], (s_nAwake - i - 1) * sizeof(s_apAwake[0]));
            --s_nAwake;
            break;
        }
    }
}

// Dromed.exe 0x00517560 (cPhysModel::SetSleep). Awake: off the sleeping
// flag, the models it touches woken too (WakeUpContacts, 0x00509F90), on
// the moving list (cPhysModels::StartMoving, 0x0051BCA0), PhysWokeUp.
// Asleep: off the moving list (StopMoving, 0x0051BB50), PhysFellAsleep.
// A model that removes itself on sleep (kPMF_RemovesOnSleep, the weapons'
// projectiles: step 5) only falls asleep here, and the projectile's firer
// (SetProjectileFirer) is not kept.
int PhysSetObjModelSleep(sPhysObjModel *m, int sleep)
{
    int i, k;

    if (!sleep) {
        if (m->awake)
            return TRUE;
        if (!CanSimulate(m))
            return FALSE;
        if (m->dyn == NULL && (m->dyn = MakeDyn(m)) == NULL)
            return FALSE;
        if (s_nAwake == MAX_AWAKE_MODELS) {
            ThiefLogAlways("physics: more than %d awake models, obj %ld sleeps on", MAX_AWAKE_MODELS, (long)m->obj);
            return FALSE;
        }
        m->flags &= ~kPMF_Sleeping;
        m->awake = TRUE;
        s_apAwake[s_nAwake++] = m;
        for (i = 0; i < m->dyn->numSubModels; ++i) {
            for (k = 0; k < m->dyn->sub[i].numObj; ++k)
                PhysSetObjModelSleep(m->dyn->sub[i].obj[k].model, FALSE);
        }
        PhysMessageWokeUp(m->obj);
        return TRUE;
    }
    if (!m->awake)
        return TRUE;
    RemoveAwake(m);
    m->flags |= kPMF_Sleeping;
    m->velocity = m->dyn->velocity;
    PhysMessageFellAsleep(m->obj);
    return TRUE;
}

int PhysSetObjModelVelocity(sPhysObjModel *m, const mxs_vector &velocity)
{
    sPhysModel *d;
    int i;

    if (!PhysSetObjModelSleep(m, FALSE))
        return FALSE;
    d = m->dyn;
    d->velocity = velocity;
    for (i = 0; i < d->numSubModels; ++i)
        d->sub[i].velocity = velocity;
    m->velocity = velocity;
    return TRUE;
}

// The velocity the bounces and pushes see: an awake model's simulation's,
// a sleeping one's as it fell asleep; zero for one that cannot move.
static mxs_vector ObjModelVelocity(const sPhysObjModel *m)
{
    static const mxs_vector zero = { 0, 0, 0 };

    if (m->awake && m->dyn != NULL)
        return m->dyn->velocity;
    return CanSimulate(m) ? m->velocity : zero;
}

// Port: 1.37 has every model on the moving list after a load; they fall
// asleep in the first frames. Here the ones that can move start awake
// and settle; the others cost nothing from the start.
void PhysInitObjModelSleep(void)
{
    int i, n = 0;

    for (i = 0; i < s_nAwake; ++i)
        s_apAwake[i]->awake = FALSE;
    s_nAwake = 0;
    for (i = 0; i < g_nPhysObjModels; ++i) {
        sPhysObjModel *m = &g_aPhysObjModels[i];

        ulong saved = m->flags;

        PhysFreeObjModelDyn(m);
        m->flags |= kPMF_Sleeping;
        if (CanSimulate(m) && PhysSetObjModelSleep(m, FALSE)) {
            ThiefLog("physics: obj %ld awake at load (flags 0x%lX, mass %g, elasticity %g)", (long)m->obj, saved,
                     m->mass, m->elasticity);
            ++n;
        }
    }
    ThiefLog("physics: %d of %d models awake at load", n, g_nPhysObjModels);
}

void PhysFreeObjModelDyn(sPhysObjModel *m)
{
    if (m->awake)
        RemoveAwake(m);
    free(m->dyn);
    m->dyn = NULL;
}

void PhysPlaceObjModel(sPhysObjModel *m, const mxs_vector &loc, const mxs_angvec *fac)
{
    mxs_vector delta = { loc.x - m->pos.loc.vec.x, loc.y - m->pos.loc.vec.y, loc.z - m->pos.loc.vec.z };
    int i;

    PhysSetObjModelSleep(m, TRUE);
    PhysFreeObjModelDyn(m);
    PhysObjSetRotation(m, fac);
    PhysObjSetLocation(m, loc);
    for (i = 0; i < m->numSubModels; ++i) {
        m->subLoc[i].x += delta.x;
        m->subLoc[i].y += delta.y;
        m->subLoc[i].z += delta.z;
    }
    ObjPosUpdate(m->obj, &m->pos.loc.vec, &m->pos.fac);
    PhysRefUpdate(m);
}

// WakeUpContacts (Dromed.exe 0x00509F90) for a moving model: the models it
// touches.
static void WakeUpContacts(sPhysModel *model)
{
    int i, k;

    if (model->objModel != NULL)
        PhysSetObjModelSleep(model->objModel, FALSE);
    for (i = 0; i < model->numSubModels; ++i) {
        for (k = 0; k < model->sub[i].numObj; ++k)
            PhysSetObjModelSleep(model->sub[i].obj[k].model, FALSE);
    }
}

// CheckSphereOBBContact (phcore.cpp): slow enough into the face (always
// for the player, who does not bounce) and near enough, the submodel gets
// a contact with it; the player's foot's first contact lands him, his
// first contact at all may start a climb (CheckClimb: a ladder).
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
        if (!PhysIsPlayerModel(model))
            return;
        if (i == PLAYER_FOOT && noContacts)
            PlayerMovementLandOnGround();
        if (PlayerModeLands())
            SetPlayerMode(kPM_Stand);
        if (noContacts)
            CheckClimb(model);
    }
}

// The one-dimensional elastic exchange of BounceSpheres and
// BounceSphereOBB along the normal: each velocity's part along it
// replaced by its share times scale.
static void Exchange(const mxs_vector &v1, const mxs_vector &v2, const mxs_vector &normal, float mass1, float mass2,
                     float scale, mxs_vector *res1, mxs_vector *res2)
{
    float dp1 = Dot(v1, normal), dp2 = Dot(v2, normal), sum = mass1 + mass2;
    mxs_vector n1 = { normal.x * dp1, normal.y * dp1, normal.z * dp1 };
    mxs_vector n2 = { normal.x * dp2, normal.y * dp2, normal.z * dp2 };
    mxs_vector b1 = { -n1.x, -n1.y, -n1.z }, b2 = { -n2.x, -n2.y, -n2.z };
    float a = (mass1 - mass2) / sum, b = 2 * mass2 / sum, c = 2 * mass1 / sum, d = (mass2 - mass1) / sum, len;

    len = sqrtf(Dot(b1, b1));
    if (len > 0.0f) {
        b1.x /= len;
        b1.y /= len;
        b1.z /= len;
    }
    len = sqrtf(Dot(b2, b2));
    if (len > 0.0f) {
        b2.x /= len;
        b2.y /= len;
        b2.z /= len;
    }
    *res1 = v1;
    *res2 = v2;
    PhysRemNormComp(res1, b1);
    PhysRemNormComp(res2, b2);
    res1->x += (n1.x * a + n2.x * b) * scale;
    res1->y += (n1.y * a + n2.y * b) * scale;
    res1->z += (n1.z * a + n2.z * b) * scale;
    res2->x += (n1.x * c + n2.x * d) * scale;
    res2->y += (n1.y * c + n2.y * d) * scale;
    res2->z += (n1.z * c + n2.z * d) * scale;
}

// Dromed.exe 0x0050A570 (BounceSphereOBB): along the face's normal a small
// elastic part (2 %) of the one-dimensional exchange (a location-
// controlled box that stands still counts 200); moving terrain carries
// the sphere. The box's own new velocity is dropped (a location-
// controlled box or door: zero in 1.37 too; port: no OBB moves by its
// dynamics).
static void BounceSphereOBB(sPhysModel *model, int i, sPhysObjModel *m2, const sPhysFaceContact *face)
{
    sPhysSubModel *sub = &model->sub[i];
    const mxs_vector &normal = face->plane.normal;
    mxs_vector vel2 = { 0, 0, 0 }, result, result2;
    float dp1, mass2;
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
    if (dp1 * dp1 > kBreakAllObjectContactVel)
        PhysDestroyAllObjectContacts(model, i);
    mass2 = IsLocControlled(m2) ? 200.0f : m2->mass;
    Exchange(sub->velocity, vel2, normal, model->mass, mass2, 0.02f, &result, &result2);
    model->velocity = result;
    sub->velocity = result;
    if (!PhysIsPlayerModel(model))
        WakeUpContacts(model);
}

// CheckSpheresContact (phcore.cpp, Dromed.exe 0x00512480), a submodel
// against an object's sphere: slow enough (1.37: always), a contact. A
// rope's: the player's first contact at all may grab it (CheckClimb); one
// with a rope not climbed goes again.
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
        int noContacts = !PhysInObjectContact(model) && !PhysInTerrainContact(model), k;

        PhysCreateObjectContact(model, i, m2, j);
        if (PhysIsPlayerModel(model) && i == PLAYER_FOOT && PlayerModeLands())
            SetPlayerMode(kPM_Stand);
        if (!(m2->flags & kPMF_Rope))
            return;
        if (noContacts)
            CheckClimb(model);
        if (model->climbingObj == m2->obj)
            return;
        for (k = 0; k < sub->numObj; ++k) {
            if (sub->obj[k].model == m2 && sub->obj[k].subModId == j) {
                PhysDestroyObjectContact(model, i, k);
                break;
            }
        }
    }
}

// Dromed.exe 0x0050A010 (BounceSpheres): along the line between the
// centres half of a one-dimensional elastic exchange (a location-
// controlled model counts 1000 and stands still); both models take their
// new velocity, the other one wakes up (WakeUpContacts).
static void BounceSpheres(sPhysModel *model, const sPhysClsn *clsn)
{
    sPhysSubModel *sub = &model->sub[clsn->subModId];
    sPhysObjModel *m2 = clsn->model2;
    mxs_vector normal = { clsn->loc.x - clsn->loc2.x, clsn->loc.y - clsn->loc2.y, clsn->loc.z - clsn->loc2.z };
    mxs_vector vel2, result, result2, rel;
    float len = sqrtf(Dot(normal, normal)), mass2, dp1, dp2;
    int loc2 = IsLocControlled(m2);

    if (len > 0.0f) {
        normal.x /= len;
        normal.y /= len;
        normal.z /= len;
    }
    if (loc2) {
        mass2 = 1000.0f;
        vel2.x = vel2.y = vel2.z = 0;
    } else {
        mass2 = m2->mass;
        vel2 = ObjModelVelocity(m2);
    }
    dp1 = Dot(sub->velocity, normal);
    dp2 = Dot(vel2, normal);
    rel.x = normal.x * (dp1 - dp2);
    rel.y = normal.y * (dp1 - dp2);
    rel.z = normal.z * (dp1 - dp2);
    if (Dot(rel, rel) > kBreakAllObjectContactVel) {
        PhysDestroyAllObjectContacts(model, clsn->subModId);
        if (m2->dyn != NULL && clsn->subModId2 >= 0 && clsn->subModId2 < m2->dyn->numSubModels)
            PhysDestroyAllObjectContacts(m2->dyn, clsn->subModId2);
    }
    Exchange(sub->velocity, vel2, normal, model->mass, mass2, 0.5f, &result, &result2);
    model->velocity = result;
    if (!loc2 && CanSimulate(m2))
        PhysSetObjModelVelocity(m2, result2);
    WakeUpContacts(model);
}

// Dromed.exe 0x0050AD10 (DetermineCollisionResult), for objects: an edge
// trigger gets PhysEnter or PhysExit and does nothing; a collision type
// with COLLISION_NORESULT on either side does nothing, the rest bounces
// unless a script's reply to PhysCollision says otherwise (Nothing; Slay
// and NonPhys are not carried out). The collision's events (CollideEvent:
// sounds, damage) are left out. 1.37 passes an uninitialized momentum to
// PhysCollision; the port the kinetic energy into the contact.
static int CollisionBounces(sPhysModel *model, const sPhysClsn *clsn)
{
    sPhysObjModel *m2 = clsn->model2;
    int test, reply1, reply2;

    if (m2->type[0] == kPMT_OBB && m2->edgeTrigger) {
        if (clsn->subModId2 < 0)
            PhysMessageExit(m2->obj, model->obj, clsn->subModId);
        else
            PhysMessageEnter(m2->obj, model->obj, clsn->subModId);
        return FALSE;
    }
    test = CollideTest(model->obj, m2->obj);
    if (((test >> CF_US_SHF) | (test >> CF_THEM_SHF)) & COLLISION_NORESULT)
        return FALSE;
    if (PhysNumSubscriptions() > 0) {
        mxs_vector normal, vel2 = ObjModelVelocity(m2);
        float dot, energy;

        PhysGetObjsNorm(model, clsn->subModId, m2, clsn->subModId2, &normal);
        dot = -Dot(model->velocity, normal);
        energy = dot > 0 ? 0.5f * model->mass * dot * dot : 0;
        dot = Dot(vel2, normal);
        if (dot > 0)
            energy += 0.5f * m2->mass * dot * dot;
        PhysMessageCollision(model->obj, clsn->subModId, kCollObject, m2->obj, clsn->subModId2, normal, energy,
                             clsn->clsnPt, &reply1, &reply2);
        if (reply1 == kPM_Nothing || reply2 == kPM_Nothing || reply1 == kPM_NonPhys || reply2 == kPM_NonPhys)
            return FALSE;
    }
    return TRUE;
}

// ResolveCollision (phcore.cpp, Dromed.exe 0x0050EFF0), a model against
// an object: up to the collision (all the way for an edge trigger); a
// mantle stops; a climbable OBB under the player's foot, knee or shin
// does nothing, another one's steep side he steps onto when it is low
// enough (CheckStep with RayOBBCollideCheck); a bounce makes the
// contact and exchanges the velocities into the object, and the rest of
// the frame runs again. A stationary sphere (kPC_StationaryObject) has no
// bounce in 1.37.
static void ResolveObjectCollision(sPhysModel *model, const sPhysClsn *clsn, float dt)
{
    float time = clsn->t0 + clsn->dt;
    sPhysObjModel *m2 = clsn->model2;
    int bounce;

    IntegrateToCollision(model, clsn, m2->type[0] == kPMT_OBB && m2->edgeTrigger ? 1.0f : 0.9f);
    bounce = CollisionBounces(model, clsn);
    if (PhysModelIsMantling(model)) {
        StopMantle(model);
        return;
    }
    if (PhysIsPlayerModel(model) && m2->type[0] == kPMT_OBB && clsn->subModId2 >= 0 &&
        (clsn->subModId == PLAYER_FOOT || clsn->subModId == PLAYER_SHIN || clsn->subModId == PLAYER_KNEE)) {
        if (m2->climbableSides != 0)
            bounce = FALSE;
        else {
            mxs_vector normal;

            PhysOBBGetNormal(m2, clsn->subModId2, &normal);
            if (normal.z < 0.4f && CheckStep(model, clsn, m2)) {
                PostCollisionUpdate(model, time, dt - time);
                return;
            }
        }
    }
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

static void ResolveCollisions(sPhysModel *model, float dt)
{
    while (s_nClsns > 0) {
        sPhysClsn clsn = s_aClsns[0];

        memmove(&s_aClsns[0], &s_aClsns[1], (s_nClsns - 1) * sizeof(s_aClsns[0]));
        --s_nClsns;
        if (clsn.dt <= 0)
            continue;
        if (clsn.type & kPC_Object)
            ResolveObjectCollision(model, &clsn, dt);
        else
            ResolveCollision(model, &clsn, dt);
    }
}

// Dromed.exe 0x00505BC0's other half (UpdateObjectContacts, phcore.cpp):
// a model pushes the sphere models it touches. Along the normal between
// them (level between two spheres unless one is straight above the
// other), when they move towards each other, both take the mass-weighted
// half of their velocities along it; a pushed model that its constraints
// stop constrains the pusher (and the other way round); the pushed model
// wakes up. Models that are attached, moving terrain, location-
// controlled, a pressure plate or a door neither push nor get pushed; the
// turning models' push (doors against the player) is left out (doors
// stop at the player instead, MoveObjModel).
static void UpdateObjectContacts(sPhysModel *model, float dt)
{
    const ulong kNoPush = kPMF_MovingTerrain | kPMF_PressurePlate | kPMF_Door;
    int i, k;

    (void)dt;
    if (model->objModel != NULL && (IsLocControlled(model->objModel) || (model->objModel->flags & kNoPush)))
        return;
    for (i = 0; i < model->numSubModels; ++i) {
        for (k = 0; k < model->sub[i].numObj; ++k) {
            sPhysObjModel *m2 = model->sub[i].obj[k].model;
            int j = model->sub[i].obj[k].subModId;
            mxs_vector norm, revnorm, vel1, vel2, nvel1, nvel2, resvel, relvel;
            float dp1, dp2, mass1 = model->mass, mass2 = m2->mass, rel;

            if (IsLocControlled(m2) || (m2->flags & kNoPush) || !CanSimulate(m2))
                continue;
            if (m2->dyn == NULL && (m2->dyn = MakeDyn(m2)) == NULL)
                continue;
            PhysGetObjsNorm(model, i, m2, j, &norm);
            if (model->sub[i].type == kPMT_Sphere && m2->type[j] == kPMT_Sphere && fabsf(norm.z) < 1.0f) {
                float len;

                norm.z = 0;
                len = sqrtf(Dot(norm, norm));
                if (len > 0) {
                    norm.x /= len;
                    norm.y /= len;
                }
            }
            revnorm.x = -norm.x;
            revnorm.y = -norm.y;
            revnorm.z = -norm.z;
            vel1 = model->velocity;
            vel2 = ObjModelVelocity(m2);
            PhysApplyConstraints(model, &vel1);
            PhysApplyConstraints(m2->dyn, &vel2);
            dp1 = Dot(vel1, norm);
            dp2 = Dot(vel2, norm);
            resvel.x = (norm.x * dp1 * mass1 + norm.x * dp2 * mass2) * (0.5f / (mass1 + mass2));
            resvel.y = (norm.y * dp1 * mass1 + norm.y * dp2 * mass2) * (0.5f / (mass1 + mass2));
            resvel.z = (norm.z * dp1 * mass1 + norm.z * dp2 * mass2) * (0.5f / (mass1 + mass2));
            relvel.x = vel1.x - vel2.x;
            relvel.y = vel1.y - vel2.y;
            relvel.z = vel1.z - vel2.z;
            rel = Dot(relvel, norm);
            if (!(rel < 0 && fabsf(rel) > 0.001f))
                continue;
            PhysRemNormComp(&vel1, norm);
            PhysRemNormComp(&vel2, norm);
            PhysRemNormComp(&vel1, revnorm);
            PhysRemNormComp(&vel2, revnorm);
            vel1.x += resvel.x;
            vel1.y += resvel.y;
            vel1.z += resvel.z;
            vel2.x += resvel.x;
            vel2.y += resvel.y;
            vel2.z += resvel.z;
            nvel1 = vel1;
            PhysApplyConstraints(model, &nvel1);
            nvel2 = vel2;
            PhysApplyConstraints(m2->dyn, &nvel2);
            if (nvel1.x != vel1.x || nvel1.y != vel1.y || nvel1.z != vel1.z)
                PhysAddConstraint(m2->dyn, revnorm);
            if (nvel2.x != vel2.x || nvel2.y != vel2.y || nvel2.z != vel2.z)
                PhysAddConstraint(model, norm);
            PhysApplyConstraints(model, &vel1);
            PhysApplyConstraints(m2->dyn, &vel2);
            model->velocity = vel1;
            PhysSetObjModelVelocity(m2, vel2);
        }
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
// head on its spring to its own end. On a rope, where it is on it
// (ComputeRopeSegPct).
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
    if (PhysIsRopeClimbing(model))
        PhysComputeRopeSegPct(model);
    // The model's object follows it (1.37 updates the position property of
    // every moved model's object). The player's facing is the body's
    // heading; an object's simulation goes back onto its saved model (the
    // one the other models collide with), refs and box with it.
    if (model->objModel != NULL) {
        sPhysObjModel *m = model->objModel;

        PhysObjSetLocation(m, model->pos.loc.vec);
        for (i = 0; i < model->numSubModels; ++i)
            m->subLoc[i] = model->sub[i].pos.loc.vec;
        m->velocity = model->velocity;
        ObjPosUpdate(m->obj, &m->pos.loc.vec, &m->pos.fac);
        PhysRefUpdate(m);
    } else if (gPlayerObj != OBJ_NULL) {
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

// Port: the lists are the mission's (its models go with
// PhysModelsDestroyAll).
void PhysClearMovingModels(void)
{
    int i;

    for (i = 0; i < s_nMoving; ++i)
        s_apMoving[i]->moving = FALSE;
    s_nMoving = 0;
    for (i = 0; i < s_nAwake; ++i)
        s_apAwake[i]->awake = FALSE;
    s_nAwake = 0;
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

// Port: the test hook's trace of one object (PortDebug.cpp phystrace).

// Dromed.exe 0x0050B750 (PhysicsFrame) with UpdateDynamics (0x0050B810):
// the controlled object models move first (port: MoveObjModels); then for
// the moving models (the awake objects' simulations and the player's)
// each step in turn: start of frame, controls, contacts into constraints,
// gravity and friction, the pushes between models in contact, the end of
// the frame's move and the sleep check (not the player: AllowedToSleep,
// no velocity left, at rest), and each model's terrain and object
// collisions resolved and its position updated, the objects before the
// player. Asleep, a model costs nothing here.
static void PhysicsFrame(float dt)
{
    sPhysModel *sims[MAX_AWAKE_MODELS + 1];
    int n = 0, i;

    MoveObjModels(dt);
    PhysUpdatePassThru(dt);
    for (i = 0; i < s_nAwake; ++i)
        sims[n++] = s_apAwake[i]->dyn;
    if (g_pPlayerModel != NULL)
        sims[n++] = g_pPlayerModel;
    if (n == 0)
        return;
    for (i = 0; i < n; ++i)
        StartFrame(sims[i]);
    for (i = 0; i < n; ++i)
        UpdateModelControls(sims[i]);
    for (i = 0; i < n; ++i)
        ConstrainAll(sims[i]);
    for (i = 0; i < n; ++i)
        UpdateModelDynamics(sims[i], dt);
    for (i = 0; i < n; ++i)
        UpdateObjectContacts(sims[i], dt);
    // Port: the models the pushes woke join the frame with their new
    // velocity (on 1.37's moving list at once), before the player.
    {
        int numObjs = n - (g_pPlayerModel != NULL), k;

        for (k = numObjs; k < s_nAwake && n <= MAX_AWAKE_MODELS; ++k) {
            sPhysModel *woken = s_apAwake[k]->dyn;

            StartFrame(woken);
            ConstrainAll(woken);
            if (g_pPlayerModel != NULL) {
                sims[n] = g_pPlayerModel;
                sims[n - 1] = woken;
            } else
                sims[n] = woken;
            ++n;
        }
    }
    for (i = 0; i < n; ++i) {
        sPhysModel *model = sims[i];

        PhysUpdateModel(model, dt);
        UpdateMantling(model, dt);
        if (model->objModel != NULL && model->allowedToSleep && model->atRest && IsZeroVector(model->velocity)) {
            PhysSetObjModelSleep(model->objModel, TRUE);
            sims[i] = NULL;
            if (model->obj == s_traceObj)
                ThiefLogAlways("phystrace: obj %ld asleep after %.3f s at %.2f %.2f %.2f", (long)model->obj,
                               s_traceTime, model->pos.loc.vec.x, model->pos.loc.vec.y, model->pos.loc.vec.z);
        }
    }
    for (i = 0; i < n; ++i) {
        sPhysModel *model = sims[i];

        if (model == NULL || (model->objModel != NULL && !model->objModel->awake))
            continue;
        s_nClsns = 0;
        CheckModelTerrainCollisions(model, 0, dt);
        FindNearModels(model);
        CheckModelObjectCollisions(model, 0, dt);
        ResolveCollisions(model, dt);
        UpdatePositions(model);
        if (model->obj == s_traceObj && model->objModel != NULL) {
            s_traceTime += dt;
            if (s_nTraceLines < 400) {
                ++s_nTraceLines;
                ThiefLogAlways("phystrace: obj %ld t %.3f at %.2f %.2f %.2f velocity %.2f %.2f %.2f", (long)model->obj,
                               s_traceTime, model->pos.loc.vec.x, model->pos.loc.vec.y, model->pos.loc.vec.z,
                               model->velocity.x, model->velocity.y, model->velocity.z);
            }
        }
    }
}

void PhysTraceObj(ObjID obj)
{
    s_traceObj = obj;
    s_traceTime = 0;
    s_nTraceLines = 0;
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
