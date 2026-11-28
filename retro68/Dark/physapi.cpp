// Thief PPC: src\physics\physapi.cpp (Dromed.exe module physapi.obj), the
// physics' interface, the part the player needs: the default player model,
// its velocity controls, the friction under it and its camera position.

#include "phmod.h"

#include <math.h>

#include <stdlib.h>
#include <string.h>

#include "objpos.h"
#include "physapi.h"
#include "playrobj.h"

const mxs_vector kGravityDir = { 0, 0, -1 };

sPhysModel *g_pPlayerModel;

static void SetSubModel(sPhysModel *model, int i, float z, float radius)
{
    sPhysSubModel *sub = &model->sub[i];

    sub->offset.x = sub->offset.y = 0;
    sub->offset.z = z;
    sub->radius = radius;
    // cPhysSphereModel::SetRadius: a sphere of no size is a point.
    sub->type = radius < 0.0001f ? kPMT_Point : kPMT_Sphere;
}

// PhysCreateDefaultPlayer (physapi.cpp): five submodels, the head and
// body spheres of the player's radius, knee, shin and foot points; mass
// 180, no bounce, the head on a spring. The player's object position is
// the model's location (pos); the start marker's.
void PhysCreateDefaultPlayer(const mxs_vector &pos, float heading)
{
    sPhysModel *model;
    int i;

    PhysDestroyPlayer();
    model = (sPhysModel *)calloc(1, sizeof(sPhysModel));
    if (model == NULL)
        return;
    model->numSubModels = 5;
    SetSubModel(model, PLAYER_HEAD, PLAYER_HEAD_POS, PLAYER_RADIUS);
    SetSubModel(model, PLAYER_BODY, PLAYER_BODY_POS, PLAYER_RADIUS);
    SetSubModel(model, PLAYER_KNEE, PLAYER_KNEE_POS, 0.0f);
    SetSubModel(model, PLAYER_SHIN, PLAYER_SHIN_POS, 0.0f);
    SetSubModel(model, PLAYER_FOOT, PLAYER_FOOT_POS, 0.0f);
    model->elasticity = 0.0f;
    model->mass = 180.0f;
    model->density = 0.9f;
    model->sub[PLAYER_HEAD].springTension = DEFAULT_SPRING_TENSION;
    model->sub[PLAYER_HEAD].springDamping = DEFAULT_SPRING_DAMPING;
    model->ctrl.velocityRate = 1.0f;
    model->heading = heading;
    model->pos.loc.cell = model->pos.loc.hint = CELL_INVALID;
    PhysSetLocation(&model->pos.loc, pos);
    model->pos.target = model->pos.end = model->pos.loc;
    for (i = 0; i < model->numSubModels; ++i) {
        sPhysSubModel *sub = &model->sub[i];
        mxs_vector at = { pos.x, pos.y, pos.z + sub->offset.z };

        sub->pos.loc.cell = sub->pos.loc.hint = CELL_INVALID;
        PhysSetLocation(&sub->pos.loc, at);
        sub->pos.target = sub->pos.end = sub->pos.loc;
    }
    g_pPlayerModel = model;
}

void PhysDestroyPlayer(void)
{
    free(g_pPlayerModel);
    g_pPlayerModel = NULL;
}

// PhysGetFriction (physapi.cpp): per contact underneath, kFrictionFactor ·
// kGravityAmt times how much it faces up; nothing in the air. TRUE when
// the model's base friction (water) is used instead.
int PhysGetFriction(sPhysModel *model, float *friction)
{
    int i, j;
    float dp;

    *friction = 0;
    for (i = 0; i < model->numSubModels; ++i) {
        const sPhysSubModel *sub = &model->sub[i];

        for (j = 0; j < sub->numFace; ++j) {
            dp = sub->face[j].plane.normal.x * kGravityDir.x + sub->face[j].plane.normal.y * kGravityDir.y +
                 sub->face[j].plane.normal.z * kGravityDir.z;
            *friction += kFrictionFactor * (dp < 0 ? -dp : 0) * kGravityAmt;
        }
        for (j = 0; j < sub->numEdge; ++j) {
            mxs_vector n = PhysEdgeNormal(&sub->edge[j], sub->pos.loc.vec);

            dp = n.x * kGravityDir.x + n.y * kGravityDir.y + n.z * kGravityDir.z;
            *friction += kFrictionFactor * (dp < 0 ? -dp : 0) * kGravityAmt;
        }
        for (j = 0; j < sub->numVertex; ++j) {
            mxs_vector n = PhysVertexNormal(&sub->vertex[j], sub->pos.loc.vec);

            dp = n.x * kGravityDir.x + n.y * kGravityDir.y + n.z * kGravityDir.z;
            *friction += kFrictionFactor * (dp < 0 ? -dp : 0) * kGravityAmt;
        }
    }
    if (*friction == 0 && model->baseFriction > 0) {
        *friction = model->baseFriction;
        return TRUE;
    }
    return FALSE;
}

// Dromed.exe 0x0052A7D0
void PhysAxisControlVelocity(int axis, float speed)
{
    if (g_pPlayerModel != NULL)
        PhysCtrlSetVelocity(g_pPlayerModel, axis, speed, 1.0f);
}

// Dromed.exe 0x0052A860
void PhysStopAxisControlVelocity(int axis)
{
    if (g_pPlayerModel != NULL)
        PhysCtrlStopVelocity(g_pPlayerModel, axis);
}

// Dromed.exe 0x0052DE00 (PhysPlayerJump): with friction under the player
// (more than 0.5), the level part of its velocity times 1.4 plus
// jumpSpeed up, times the friction when that is at most 1; the player
// leaves the ground in the jump mode. Water, climbing and mantling are
// not in the port yet.
void PhysPlayerJump(float jumpSpeed)
{
    sPhysModel *model = g_pPlayerModel;
    mxs_vector velocity;
    float friction, dp;

    if (model == NULL)
        return;
    PhysGetFriction(model, &friction);
    if (friction <= 0.5f)
        return;
    velocity = model->velocity;
    dp = velocity.x * kGravityDir.x + velocity.y * kGravityDir.y + velocity.z * kGravityDir.z;
    velocity.x = (velocity.x - kGravityDir.x * dp) * 1.4f - kGravityDir.x * jumpSpeed;
    velocity.y = (velocity.y - kGravityDir.y * dp) * 1.4f - kGravityDir.y * jumpSpeed;
    velocity.z = (velocity.z - kGravityDir.z * dp) * 1.4f - kGravityDir.z * jumpSpeed;
    if (friction <= 1.0f) {
        velocity.x *= friction;
        velocity.y *= friction;
        velocity.z *= friction;
    }
    model->velocity = velocity;
    if (GetPlayerMode() == kPM_Stand || GetPlayerMode() == kPM_Crouch)
        SetPlayerMode(kPM_Jump);
    PhysDestroyAllTerrainContacts(model, PLAYER_FOOT);
    PlayerMovementLeaveGround();
}

// PhysObjOnGround (physapi.cpp): a terrain contact of any submodel faces
// up. Object contacts are not in the port's physics yet.
int PhysObjOnGround(const sPhysModel *model)
{
    int i, j;

    for (i = 0; i < model->numSubModels; ++i) {
        const sPhysSubModel *sub = &model->sub[i];

        for (j = 0; j < sub->numFace; ++j) {
            const mxs_vector &n = sub->face[j].plane.normal;

            if (n.x * kGravityDir.x + n.y * kGravityDir.y + n.z * kGravityDir.z < 0)
                return TRUE;
        }
        for (j = 0; j < sub->numEdge; ++j) {
            mxs_vector n = PhysEdgeNormal(&sub->edge[j], sub->pos.loc.vec);

            if (n.x * kGravityDir.x + n.y * kGravityDir.y + n.z * kGravityDir.z < 0)
                return TRUE;
        }
        for (j = 0; j < sub->numVertex; ++j) {
            mxs_vector n = PhysVertexNormal(&sub->vertex[j], sub->pos.loc.vec);

            if (n.x * kGravityDir.x + n.y * kGravityDir.y + n.z * kGravityDir.z < 0)
                return TRUE;
        }
    }
    return FALSE;
}

// ---------------------------------------------------------------- by object

// The one model there is, if obj is its object (the player).
static sPhysModel *ObjModel(ObjID obj)
{
    return obj != OBJ_NULL && obj == gPlayerObj ? g_pPlayerModel : NULL;
}

static mxs_ang DegToAng(float degrees)
{
    return (mxs_ang)(long)floorf(degrees * (65536.0f / 360.0f) + 0.5f);
}

// Dromed.exe 0x0052B250
int PhysObjHasPhysics(ObjID obj)
{
    return ObjModel(obj) != NULL;
}

// Dromed.exe 0x0052A1A0
void PhysGetSubModLocation(ObjID obj, int subModId, mxs_vector *loc)
{
    sPhysModel *model = ObjModel(obj);

    if (model == NULL || subModId < 0 || subModId >= model->numSubModels) {
        loc->x = loc->y = loc->z = 0;
        return;
    }
    *loc = model->sub[subModId].pos.loc.vec;
}

// Dromed.exe 0x0052A2A0: the body's facing.
void PhysGetModRotation(ObjID obj, mxs_angvec *ang)
{
    sPhysModel *model = ObjModel(obj);

    ang->tx = ang->ty = ang->tz = 0;
    if (model != NULL)
        ang->tz = DegToAng(model->heading);
}

// Dromed.exe 0x0052A450: the head's pitch (its turn is the body's).
void PhysGetSubModRotation(ObjID obj, int subModId, mxs_angvec *ang)
{
    sPhysModel *model = ObjModel(obj);

    ang->tx = ang->ty = ang->tz = 0;
    if (model != NULL && subModId == PLAYER_HEAD)
        ang->ty = DegToAng(model->headPitch);
}

// Dromed.exe 0x0052A300: the head's pitch; a turn goes onto the body, as
// playerHeadControl does in 1.37.
void PhysSetSubModRotation(ObjID obj, int subModId, const mxs_angvec *ang)
{
    sPhysModel *model = ObjModel(obj);

    if (model == NULL || subModId != PLAYER_HEAD)
        return;
    model->headPitch = (short)ang->ty * (360.0f / 65536.0f);
    if (ang->tz != 0) {
        model->heading += ang->tz * (360.0f / 65536.0f);
        if (model->heading >= 360.0f)
            model->heading -= 360.0f;
    }
}

// Dromed.exe 0x0052A600: the model and every submodel.
void PhysSetVelocity(ObjID obj, const mxs_vector *velocity)
{
    sPhysModel *model = ObjModel(obj);

    if (model != NULL)
        model->velocity = *velocity;
}

void PhysCreateDefaultPlayerObj(ObjID obj)
{
    Position *pos = ObjPosGet(obj);

    if (pos == NULL || obj != gPlayerObj)
        return;
    PhysCreateDefaultPlayer(pos->loc.vec, pos->fac.tz * (360.0f / 65536.0f));
}
