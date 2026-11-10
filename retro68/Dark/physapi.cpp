// Thief PPC: src\physics\physapi.cpp (Dromed.exe module physapi.obj), the
// physics' interface, the part the player needs: the default player model,
// its velocity controls, the friction under it and its camera position.

#include "phmod.h"

#include <stdlib.h>
#include <string.h>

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

void PhysGetPlayerEye(mxs_vector *pos, float *heading, float *pitch)
{
    mxs_vector eye = PlayerGetEyeOffset();

    *pos = g_pPlayerModel->sub[PLAYER_HEAD].pos.loc.vec;
    pos->x += eye.x;
    pos->y += eye.y;
    pos->z += eye.z;
    *heading = g_pPlayerModel->heading;
    *pitch = g_pPlayerModel->headPitch;
}
