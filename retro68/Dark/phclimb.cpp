// Thief PPC: src\physics\phclimb.cpp (Dromed.exe module phclimb.obj), the
// player climbing and mantling:
//
//   CheckClimb: an object contact with a climbable side of an OBB (a
//   ladder) the player faces, or with a rope point ahead of him, makes
//   him climb it: the climb mode, the object his ground, and the
//   constraints of phcore.cpp's ConstrainFromObjects hold him on it (on
//   a rope phmod.cpp's UpdateRopeClimbing and ComputeRopeSegPct move him
//   along its segments). No gravity while climbing (phcore.cpp).
//   BreakClimb lets go, jumping off away from a ladder or through the
//   rope.
//
//   CheckMantle (jump held, a wall before the head): casts up over the
//   head, forward and down find a ledge; the mantle then runs through its
//   states (UpdateMantling, after each frame's model update): the body
//   under the head, up in front of the wall until the head is over the
//   ledge, all submodels into the head moved onto the ledge, up again,
//   then the body back under it, standing on the ledge (BreakMantle).
//   Mantling is against the terrain only (the casts are world rep casts).
//
// The sounds (garclimb, garclimbend schemas) are not here yet; climbable
// textures (GetObjClimbability) neither, Thief's textures have none.

#include "phmod.h"
#include "phmodata.h"

#include <math.h>

#include "simtime.h"
#include "thief_platform.h"

static inline float Dot(const mxs_vector &a, const mxs_vector &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// The model's facing's first axis (level for the player, who turns by
// heading only).
static mxs_vector Facing(const sPhysModel *model)
{
    float h = model->heading * (3.14159265f / 180.0f);
    mxs_vector fwd = { cosf(h), sinf(h), 0 };

    return fwd;
}

// The player's submodel offsets (PhysCreateDefaultPlayer's).
static void DefaultOffsets(sPhysModel *model)
{
    model->sub[PLAYER_HEAD].offset.z = PLAYER_HEAD_POS;
    model->sub[PLAYER_BODY].offset.z = PLAYER_BODY_POS;
    model->sub[PLAYER_KNEE].offset.z = PLAYER_KNEE_POS;
    model->sub[PLAYER_SHIN].offset.z = PLAYER_SHIN_POS;
    model->sub[PLAYER_FOOT].offset.z = PLAYER_FOOT_POS;
}

static void ZeroOffsets(sPhysModel *model)
{
    int i;

    for (i = 0; i < model->numSubModels; ++i)
        model->sub[i].offset.x = model->sub[i].offset.y = model->sub[i].offset.z = 0;
}

int PhysModelIsMantling(const sPhysModel *model)
{
    return model->mantlingState > 0 && model->mantlingState < 5;
}

int PhysPlayerIsMantling(void)
{
    return g_pPlayerModel != NULL && PhysModelIsMantling(g_pPlayerModel);
}

int PhysPlayerIsClimbing(void)
{
    return g_pPlayerModel != NULL && g_pPlayerModel->climbingObj != OBJ_NULL;
}

// Port: a rope the player let go of is not collided with for a second
// (1.37: the rope model's pass-through time, which CheckModelObjectCollisions
// tests), so that a jump through it does not catch it again at once.
static sPhysObjModel *s_pPassThru;
static float s_passThruTime;

int PhysObjModelPassThru(const sPhysObjModel *model)
{
    return model == s_pPassThru && s_passThruTime > 0.0f;
}

void PhysUpdatePassThru(float dt)
{
    if (s_pPassThru == NULL)
        return;
    s_passThruTime -= dt;
    if (s_passThruTime <= 0.0f)
        s_pPassThru = NULL;
}

void PhysClearPassThru(void)
{
    s_pPassThru = NULL;
    s_passThruTime = 0;
}

// The player climbs: the climb mode, the object is his ground, the
// foot's last step here.
static void StartClimbing(sPhysModel *model, int i)
{
    ThiefLog("phys: climbs obj %d (submodel %d, rope segment %d) at %.2f %.2f %.2f", (int)model->climbingObj, i,
             model->ropeSegment, model->pos.loc.vec.x, model->pos.loc.vec.y, model->pos.loc.vec.z);
    PhysConstrainFromObjects(model, i);
    if (!PhysIsPlayerModel(model))
        return;
    SetPlayerMode(kPM_Climb);
    PlayerMovementSetGroundObj(TRUE);
    PlayerMovementSetLastFoot(model->sub[PLAYER_FOOT].pos.loc.vec, (long)GetSimTime());
}

// Dromed.exe 0x004FDBE0 (CheckClimb): the first object contact of a
// submodel that is a climbable side of an OBB the player does not face
// away from (the side's normal against his facing), or a rope point
// ahead of the submodel; on a rope the segment is the one above the
// point (1..7). 1.37 also pushes the rope (its point's velocity plus five
// times the head's, level); the port's ropes do not move.
int CheckClimb(sPhysModel *model)
{
    mxs_vector fwd;
    int i, k;

    if (!PhysIsPlayerModel(model))
        return FALSE;
    fwd = Facing(model);
    for (i = 0; i < model->numSubModels; ++i) {
        sPhysSubModel *sub = &model->sub[i];

        for (k = 0; k < sub->numObj; ++k) {
            sPhysObjModel *m2 = sub->obj[k].model;
            int side = sub->obj[k].subModId;

            if (m2->type[0] == kPMT_OBB) {
                mxs_vector normal;

                if (!(m2->climbableSides & (1 << side)))
                    continue;
                PhysOBBGetNormal(m2, side, &normal);
                if (Dot(normal, fwd) > 0.0f)
                    continue;
                model->climbingObj = m2->obj;
                StartClimbing(model, i);
                return TRUE;
            }
            if (m2->flags & kPMF_Rope) {
                mxs_vector d = { m2->subLoc[side].x - sub->pos.loc.vec.x, m2->subLoc[side].y - sub->pos.loc.vec.y,
                                 m2->subLoc[side].z - sub->pos.loc.vec.z };

                if (Dot(fwd, d) <= 0.0f)
                    continue;
                model->climbingObj = m2->obj;
                model->ropeSegment = side < 1 ? 1 : side > m2->numSubModels - 1 ? m2->numSubModels - 1 : side;
                StartClimbing(model, i);
                return TRUE;
            }
        }
    }
    return FALSE;
}

// Dromed.exe 0x004FD680 (BreakClimb): off a rope, or at the top of a
// ladder (the model within 1 of the top along the box's up axis), the
// player jumps through it (twice his facing plus a little up), the rope
// is not collided with for a while; else off the ladder's side he
// touches. Jumping, the velocity gets five times the jump's direction:
// facing the side, his facing mirrored at it (halved); else his facing,
// or through it the direction through. All contacts go, the head's spring
// is the default again; the jump or stand mode. jumpThru as 1.37: decided
// here (the argument is overwritten).
void BreakClimb(sPhysModel *model, int jumping, int jumpThru)
{
    sPhysObjModel *m2;
    mxs_vector normal = { 0, 0, 0 }, fwd, up = { 0, 0, 1 };
    int i, k;

    if (!PhysIsPlayerModel(model) || model->climbingObj == OBJ_NULL)
        return;
    jumpThru = PhysIsRopeClimbing(model);
    m2 = PhysModelsGet(model->climbingObj);
    fwd = Facing(model);
    if (m2 != NULL) {
        if (m2->type[0] == kPMT_OBB) {
            mxs_vector m[3], top, proj, d;
            float dp;

            PhysAngToMat(&m2->pos.fac, m);
            top.x = m2->pos.loc.vec.x + m[2].x * m2->edgeLen.z * 0.5f;
            top.y = m2->pos.loc.vec.y + m[2].y * m2->edgeLen.z * 0.5f;
            top.z = m2->pos.loc.vec.z + m[2].z * m2->edgeLen.z * 0.5f;
            d.x = model->pos.loc.vec.x - m2->pos.loc.vec.x;
            d.y = model->pos.loc.vec.y - m2->pos.loc.vec.y;
            d.z = model->pos.loc.vec.z - m2->pos.loc.vec.z;
            dp = Dot(d, m[2]);
            proj.x = m2->pos.loc.vec.x + m[2].x * dp - top.x;
            proj.y = m2->pos.loc.vec.y + m[2].y * dp - top.y;
            proj.z = m2->pos.loc.vec.z + m[2].z * dp - top.z;
            if (Dot(proj, proj) >= 1.0f) {
                for (i = 0; i < model->numSubModels && Dot(normal, normal) < 0.0001f; ++i) {
                    for (k = 0; k < model->sub[i].numObj; ++k) {
                        if (model->sub[i].obj[k].model == m2) {
                            PhysOBBGetNormal(m2, model->sub[i].obj[k].subModId, &normal);
                            break;
                        }
                    }
                }
            } else
                jumpThru = TRUE;
        } else if (m2->flags & kPMF_Rope)
            jumpThru = TRUE;
    }
    if (jumpThru) {
        normal.x = fwd.x * 2.0f + up.x * 0.1f;
        normal.y = fwd.y * 2.0f + up.y * 0.1f;
        normal.z = fwd.z * 2.0f + up.z * 0.1f;
        if (m2 != NULL && (m2->flags & kPMF_Rope)) {
            s_pPassThru = m2;
            s_passThruTime = 1.0f;
        }
    }
    if (Dot(normal, normal) >= 0.0001f && jumping) {
        mxs_vector dir;
        float dp = Dot(fwd, normal);

        if (dp <= 0.0f) {
            dir.x = (fwd.x - normal.x * dp * 2.0f) * 0.5f;
            dir.y = (fwd.y - normal.y * dp * 2.0f) * 0.5f;
            dir.z = (fwd.z - normal.z * dp * 2.0f) * 0.5f;
        } else if (!jumpThru)
            dir = fwd;
        else
            dir = normal;
        model->velocity.x += dir.x * 5.0f;
        model->velocity.y += dir.y * 5.0f;
        model->velocity.z += dir.z * 5.0f;
    }
    ThiefLog("phys: lets go of obj %d%s at %.2f %.2f %.2f velocity %.2f %.2f %.2f", (int)model->climbingObj,
             jumping ? " jumping" : "", model->pos.loc.vec.x, model->pos.loc.vec.y, model->pos.loc.vec.z,
             model->velocity.x, model->velocity.y, model->velocity.z);
    for (i = 0; i < model->numSubModels; ++i) {
        PhysDestroyAllTerrainContacts(model, i);
        PhysDestroyAllObjectContacts(model, i);
    }
    model->sub[PLAYER_HEAD].springTension = DEFAULT_SPRING_TENSION;
    model->climbingObj = OBJ_NULL;
    model->ropeSegment = -1;
    PlayerMovementSetGroundObj(FALSE);
    SetPlayerMode(jumping ? kPM_Jump : kPM_Stand);
}

// Dromed.exe 0x004FE100 (BreakMantle): the submodels' offsets and the
// head's spring back to the default, the model put down where it is,
// the motions on again. Where that is no valid position, the nearest one
// back along the facing or up (0.1 steps up to 4).
void BreakMantle(sPhysModel *model)
{
    mxs_vector loc, fwd, at, delta;
    float dist;
    int valid;

    if (!PhysIsPlayerModel(model))
        return;
    if (model->mantlingState != 0)
        ThiefLog("phys: mantle ends in state %d at %.2f %.2f %.2f", model->mantlingState, model->pos.loc.vec.x,
                 model->pos.loc.vec.y, model->pos.loc.vec.z);
    DefaultOffsets(model);
    model->sub[PLAYER_HEAD].springTension = DEFAULT_SPRING_TENSION;
    PhysSetModLocation(model, model->pos.loc.vec);
    PlayerMotionActivate(kMoEnable);
    model->mantlingState = 0;
    loc = model->pos.loc.vec;
    fwd = Facing(model);
    at = loc;
    valid = PhysObjValidPos(model, NULL);
    for (dist = 0.1f; !valid && dist < 4.0f; dist += 0.1f) {
        at.x = loc.x - fwd.x * dist;
        at.y = loc.y - fwd.y * dist;
        at.z = loc.z - fwd.z * dist;
        delta.x = at.x - loc.x;
        delta.y = at.y - loc.y;
        delta.z = at.z - loc.z;
        if (PhysObjValidPos(model, &delta)) {
            valid = TRUE;
            break;
        }
        at = loc;
        at.z += dist;
        delta.x = delta.y = 0;
        delta.z = dist;
        if (PhysObjValidPos(model, &delta)) {
            valid = TRUE;
            break;
        }
    }
    if (valid && (at.x != loc.x || at.y != loc.y || at.z != loc.z))
        PhysSetModLocation(model, at);
}

// One of CheckMantle's casts: TRUE when it hits, *hit then where.
static int Cast(Location *start, const mxs_vector &endVec, Location *hit)
{
    Location end;

    MakeHintedLocationFromVector(&end, &endVec, start);
    return !PortalRaycast(start, &end, hit, 0);
}

// Dromed.exe 0x004FE3C0 (CheckMantle): the player holding jump. From the
// head up by the ledge height (3.5), then forward by twice its radius
// along the level facing, both clear, then down by twice the ledge height
// onto a floor: a ledge. Where the wall is (forward from the head, the
// body or the foot), the mantle's target is 0.55 of the step back from
// it, else under the body; its height puts the head just over the ledge.
// Mantling (also an earlier mantle), the target and the step over the
// ledge from there 3 higher must be valid positions, else the mantle
// stops.
int CheckMantle(sPhysModel *model)
{
    const mxs_vector ledge = { 0, 0, 3.5f };
    sPhysSubModel *head = &model->sub[PLAYER_HEAD];
    float radius = head->radius, ledgeZ;
    mxs_vector fwd, movement, endVec, delta;
    Location start, hit;

    if (!PhysIsPlayerModel(model) || !IsJumping())
        return FALSE;
    fwd = Facing(model);
    if (Dot(fwd, fwd) >= 0.0001f) {
        float len = sqrtf(Dot(fwd, fwd));

        fwd.x /= len;
        fwd.y /= len;
        fwd.z /= len;
    }
    movement.x = fwd.x * radius * 2.0f;
    movement.y = fwd.y * radius * 2.0f;
    movement.z = fwd.z * radius * 2.0f;
    MakeHintedLocationFromVector(&start, &head->pos.loc.vec, &head->pos.loc);
    endVec.x = start.vec.x + ledge.x;
    endVec.y = start.vec.y + ledge.y;
    endVec.z = start.vec.z + ledge.z;
    if (Cast(&start, endVec, &hit))
        return FALSE;
    MakeHintedLocationFromVector(&start, &endVec, &start);
    endVec.x += movement.x;
    endVec.y += movement.y;
    endVec.z += movement.z;
    if (Cast(&start, endVec, &hit))
        return FALSE;
    MakeHintedLocationFromVector(&start, &endVec, &start);
    endVec.x -= ledge.x * 2.0f;
    endVec.y -= ledge.y * 2.0f;
    endVec.z -= ledge.z * 2.0f;
    if (Cast(&start, endVec, &hit)) {
        static const int kFrom[3] = { PLAYER_HEAD, PLAYER_BODY, PLAYER_FOOT };
        mxs_vector target;
        Location wall;
        int k, found = FALSE;

        ledgeZ = hit.vec.z;
        for (k = 0; k < 3 && !found; ++k) {
            const mxs_vector &from = model->sub[kFrom[k]].pos.loc.vec;

            MakeHintedLocationFromVector(&start, &from, &model->pos.loc);
            endVec.x = from.x + movement.x;
            endVec.y = from.y + movement.y;
            endVec.z = from.z + movement.z;
            if (Cast(&start, endVec, &wall)) {
                target.x = wall.vec.x - movement.x * 0.55f;
                target.y = wall.vec.y - movement.y * 0.55f;
                found = TRUE;
            }
        }
        if (!found) {
            target.x = model->sub[PLAYER_BODY].pos.loc.vec.x;
            target.y = model->sub[PLAYER_BODY].pos.loc.vec.y;
        }
        target.z = radius * 1.02f + ledgeZ - 1.8f - (-1.0f);
        model->mantlingTarget = target;
        model->mantlingState = 1;
        PlayerMotionActivate(kMoDisable);
        ThiefLog("phys: mantle onto the ledge at z %.2f from %.2f %.2f %.2f, target %.2f %.2f %.2f", ledgeZ,
                 model->pos.loc.vec.x, model->pos.loc.vec.y, model->pos.loc.vec.z, target.x, target.y, target.z);
    }
    if (!PhysModelIsMantling(model))
        return FALSE;
    delta.x = model->mantlingTarget.x - model->pos.loc.vec.x;
    delta.y = model->mantlingTarget.y - model->pos.loc.vec.y;
    delta.z = model->mantlingTarget.z - model->pos.loc.vec.z;
    if (PhysObjValidPos(model, &delta)) {
        delta.x += movement.x;
        delta.y += movement.y;
        delta.z += movement.z - (-3.0f);
        if (PhysObjValidPos(model, &delta))
            return TRUE;
    }
    BreakMantle(model);
    return FALSE;
}

// The head's velocity times scale, its end from there.
static void PushHead(sPhysModel *model, float scale, float dt)
{
    sPhysSubModel *head = &model->sub[PLAYER_HEAD];

    head->velocity.x *= scale;
    head->velocity.y *= scale;
    head->velocity.z *= scale;
    PhysUpdateSubModEndLocation(model, PLAYER_HEAD, dt);
}

// Dromed.exe 0x004FEDE0 (UpdateMantling), after the model's update each
// frame:
//   1: for 0.3 s the body under the head;
//   2: the model to the mantle target, the head (its spring weaker the
//      farther it is) after it; there all submodels go into the head and
//      the target is 2.4 ahead over the ledge, the head's spring very weak;
//   3: for 0.4 s the head pushed there (ten times its velocity); then
//      the target 0.8 higher, the head 1.8 above the model again;
//   4: the head pushed (its velocity times 30 / distance², 30..50) until
//      it is there; then the other submodels back at their offsets, the
//      model 3.1 over the floor under it;
//   5: BreakMantle.
// The time is 1.37's static (0x007E0D2C): one mantle at a time.
static float s_mantleTime;

void UpdateMantling(sPhysModel *model, float dt)
{
    sPhysSubModel *head = &model->sub[PLAYER_HEAD];
    mxs_vector target, delta;
    float mag2;

    switch (model->mantlingState) {
    case 1:
        s_mantleTime += dt;
        if (s_mantleTime <= 0.3f) {
            target.x = head->pos.loc.vec.x;
            target.y = head->pos.loc.vec.y;
            target.z = model->pos.loc.vec.z;
            PhysSetTargetLocation(model, target);
        } else {
            s_mantleTime = 0;
            model->mantlingState = 2;
        }
        break;
    case 2:
        target = model->mantlingTarget;
        PhysSetTargetLocation(model, target);
        delta.x = head->pos.target.vec.x - head->pos.loc.vec.x;
        delta.y = head->pos.target.vec.y - head->pos.loc.vec.y;
        delta.z = head->pos.target.vec.z - head->pos.loc.vec.z;
        mag2 = Dot(delta, delta);
        if (mag2 >= 0.0001f) {
            head->springTension = (mag2 >= 1.0f ? 1.0f / mag2 : 1.0f) * 0.6f;
            PhysSetTargetLocation(model, target);
        } else {
            mxs_vector fwd = Facing(model);

            PhysSetLocation(&model->pos.loc, head->pos.loc.vec);
            ZeroOffsets(model);
            model->mantlingTarget.x = model->pos.loc.vec.x + fwd.x * 2.4f;
            model->mantlingTarget.y = model->pos.loc.vec.y + fwd.y * 2.4f;
            model->mantlingTarget.z = model->pos.loc.vec.z + fwd.z * 2.4f;
            PhysSetTargetLocation(model, head->pos.loc.vec);
            head->springTension = 0.012f;
            model->mantlingState = 3;
            s_mantleTime = 0;
        }
        break;
    case 3:
        target = model->mantlingTarget;
        PhysSetTargetLocation(model, target);
        s_mantleTime += dt;
        if (s_mantleTime <= 0.4f) {
            PushHead(model, 10.0f, dt);
            break;
        }
        target = model->pos.loc.vec;
        target.z += 0.8f;
        head->offset.x = head->offset.y = 0;
        head->offset.z = PLAYER_HEAD_POS;
        model->mantlingTarget = target;
        PhysSetTargetLocation(model, target);
        model->mantlingState = 4;
        s_mantleTime = 0;
        break;
    case 4:
        target = model->mantlingTarget;
        PhysSetTargetLocation(model, target);
        delta.x = head->pos.target.vec.x - head->pos.loc.vec.x;
        delta.y = head->pos.target.vec.y - head->pos.loc.vec.y;
        delta.z = head->pos.target.vec.z - head->pos.loc.vec.z;
        mag2 = Dot(delta, delta);
        if (mag2 < 0.0001f) {
            Location start, end, hit;

            model->sub[PLAYER_BODY].offset.z = PLAYER_BODY_POS;
            model->sub[PLAYER_KNEE].offset.z = PLAYER_KNEE_POS;
            model->sub[PLAYER_SHIN].offset.z = PLAYER_SHIN_POS;
            model->sub[PLAYER_FOOT].offset.z = PLAYER_FOOT_POS;
            MakeLocationFromVector(&start, &target);
            ComputeCellForLocation(&start);
            MakeHintedLocationFromVector(&end, &target, &start);
            end.vec.z -= 4.0f;
            if (!PortalRaycast(&start, &end, &hit, 0)) {
                target = hit.vec;
                target.z -= -3.1f;
            }
            PhysSetTargetLocation(model, target);
            model->mantlingState = 5;
        } else {
            float scale = 30.0f / mag2;

            if (scale < 30.0f)
                scale = 30.0f;
            if (scale > 50.0f)
                scale = 50.0f;
            PushHead(model, scale, dt);
        }
        break;
    case 5:
        BreakMantle(model);
        break;
    default:
        break;
    }
}
