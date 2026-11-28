// Thief PPC: src\physics\physapi.cpp (Dromed.exe module physapi.obj), the
// physics' interface, the part the player needs: the default player model,
// its velocity controls, the friction under it and its camera position;
// the PHYS_SYSTEM block's read and the models' bounding boxes; by object
// the velocity and gravity of the player's and the objects' models and
// the physics' part of a launch.

#include "phmod.h"

#include <math.h>

#include <stdlib.h>
#include <string.h>

#include "appagg.h"
#include "objpos.h"
#include "phmsg.h"
#include "physapi.h"
#include "playrobj.h"
#include "propman.h"
#include "sphrcst.h"
#include "property.h"
#include "thief_platform.h"

const mxs_vector kGravityDir = { 0, 0, -1 };

sPhysModel *g_pPlayerModel;

// 0x006DBF4C g_PhysCurrentVersion: what 1.37 writes.
static const int kPhysCurrentVersion = 29;

// Dromed.exe 0x00529BC0 (PhysRead, from the PhysType property's load
// notify): the version, the models (cPhysModels::Read), the contact
// links (version 27 on, cPhysContactLinks::Read, Dromed.exe 0x005033F0:
// records by code up to kDoneContactCode 5) and the subscriptions (17
// on, cSubscribeService::Read). Port: only an empty contact list is read
// (a mission file saves none; the contacts are made again in the first
// frames).
void PhysRead(PhysReadFunc read)
{
    uchar b[4];

    read(b, 4, 1);
    g_PhysVersion = (int)ThiefReadLE32(b);
    if (g_PhysVersion < 12) {
        // 1.37 refuses below 5 ("Attempt to load outdated physics"); the
        // port reads no record older than 12 (cPhysDynData::LoadV11).
        ThiefLogAlways("physics: PHYS_SYSTEM version %d too old", g_PhysVersion);
        g_PhysVersion = kPhysCurrentVersion;
        return;
    }
    PhysModelsRead(read);
    PhysSubscriptionsReset();
    if (g_PhysVersion >= 27) {
        int code;

        read(b, 4, 1);
        code = (int)ThiefReadLE32(b);
        if (code != 5) {
            // kDoneContactCode first: a mission file saves no contacts.
            // Port: a saved game's (codes 1-4) are not read; the
            // subscriptions behind them are lost with them.
            ThiefLogAlways("physics: saved contacts (code %d) not read", code);
            g_PhysVersion = kPhysCurrentVersion;
            return;
        }
    }
    if (g_PhysVersion >= 17)
        PhysSubscriptionsRead(read);
    ThiefLog("physics: PHYS_SYSTEM version %d, %d models, %d subscriptions", g_PhysVersion, g_nPhysObjModels,
             PhysNumSubscriptions());
    g_PhysVersion = kPhysCurrentVersion;
}

static int PropRelevant(IPropertyManager *propMan, const char *name, ObjID obj)
{
    IProperty *prop = propMan->GetPropertyNamed(name);
    int relevant = prop != NULL && prop->GetID() != PROPID_NULL && prop->IsRelevant(obj);

    SafeRelease(prop);
    return relevant;
}

// Dromed.exe 0x00529CA0 (PhysUpdateProperties, after a load): the models'
// flags from the door and moving terrain properties (loaded after
// PHYS_SYSTEM may have been). The physics properties' values (PhysState
// and the others, UpdatePhysProperty) are not written back: the port's
// models keep their saved values. The ropes are deployed. Port: and the
// refs, which 1.37's
// database message rebuilds just before (PhysRefSystemRebuild), and the
// models' sleep (PhysInitObjModelSleep).
void PhysUpdateProperties(void)
{
    IPropertyManager *propMan = AppGetObj(IPropertyManager);
    int i;

    for (i = 0; i < g_nPhysObjModels; ++i) {
        sPhysObjModel *model = &g_aPhysObjModels[i];

        model->flags &= ~(kPMF_Door | kPMF_MovingTerrain);
        if (PropRelevant(propMan, "MovingTerrain", model->obj))
            model->flags |= kPMF_MovingTerrain;
        if (PropRelevant(propMan, "RotDoor", model->obj) || PropRelevant(propMan, "TransDoor", model->obj))
            model->flags |= kPMF_Door;
    }
    propMan->Release();
    // The ropes hang from their objects (1.37: DeployRope from PhysInit
    // and the rope property's load, Dromed.exe 0x00520350).
    for (i = 0; i < g_nPhysObjModels; ++i) {
        if (g_aPhysObjModels[i].flags & kPMF_Rope)
            DeployRope(&g_aPhysObjModels[i]);
    }
    PhysRefSystemRebuild();
    PhysInitObjModelSleep();
}

static void GrowBox(mxs_vector *bmin, mxs_vector *bmax, const mxs_vector &p, float r)
{
    if (p.x - r < bmin->x)
        bmin->x = p.x - r;
    if (p.y - r < bmin->y)
        bmin->y = p.y - r;
    if (p.z - r < bmin->z)
        bmin->z = p.z - r;
    if (p.x + r > bmax->x)
        bmax->x = p.x + r;
    if (p.y + r > bmax->y)
        bmax->y = p.y + r;
    if (p.z + r > bmax->z)
        bmax->z = p.z + r;
}

// Dromed.exe 0x0052C0A0 (PhysGetAABBox): spheres and points their
// submodels' spheres (a creature's 10 % larger), an OBB its turned box.
void PhysGetAABBox(const sPhysObjModel *model, mxs_vector *bmin, mxs_vector *bmax)
{
    int i;

    if (model->type[0] == kPMT_OBB) {
        mxs_vector m[3], c, ext;
        const mxs_vector &o = model->obbOffset, &e = model->edgeLen;

        PhysAngToMat(&model->pos.fac, m);
        c.x = model->pos.loc.vec.x + m[0].x * o.x + m[1].x * o.y + m[2].x * o.z;
        c.y = model->pos.loc.vec.y + m[0].y * o.x + m[1].y * o.y + m[2].y * o.z;
        c.z = model->pos.loc.vec.z + m[0].z * o.x + m[1].z * o.y + m[2].z * o.z;
        // The corners' extent: half of each edge along its turned axis.
        ext.x = (fabsf(m[0].x) * e.x + fabsf(m[1].x) * e.y + fabsf(m[2].x) * e.z) / 2;
        ext.y = (fabsf(m[0].y) * e.x + fabsf(m[1].y) * e.y + fabsf(m[2].y) * e.z) / 2;
        ext.z = (fabsf(m[0].z) * e.x + fabsf(m[1].z) * e.y + fabsf(m[2].z) * e.z) / 2;
        bmin->x = c.x - ext.x;
        bmin->y = c.y - ext.y;
        bmin->z = c.z - ext.z;
        bmax->x = c.x + ext.x;
        bmax->y = c.y + ext.y;
        bmax->z = c.z + ext.z;
        return;
    }
    if (model->numSubModels == 0) {
        *bmin = *bmax = model->pos.loc.vec;
        return;
    }
    *bmin = *bmax = model->subLoc[0];
    for (i = 0; i < model->numSubModels; ++i)
        GrowBox(bmin, bmax, model->subLoc[i], model->radius[i] * (model->flags & kPMF_Creature ? 1.1f : 1.0f));
}

// PhysGetAABBox for the player's model.
void PhysGetPlayerAABBox(const sPhysModel *model, mxs_vector *bmin, mxs_vector *bmax)
{
    int i;

    *bmin = *bmax = model->sub[0].pos.loc.vec;
    for (i = 0; i < model->numSubModels; ++i)
        GrowBox(bmin, bmax, model->sub[i].pos.loc.vec, model->sub[i].radius);
}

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
    model->obj = gPlayerObj;
    model->gravity = 1.0f;
    model->elasticity = 0.0f;
    model->mass = 180.0f;
    model->density = 0.9f;
    model->sub[PLAYER_HEAD].springTension = DEFAULT_SPRING_TENSION;
    model->sub[PLAYER_HEAD].springDamping = DEFAULT_SPRING_DAMPING;
    model->ctrl.velocityRate = 1.0f;
    model->ropeSegment = -1;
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

// PhysGetFriction (physapi.cpp, Dromed.exe 0x0052D7D0): per contact
// underneath, kFrictionFactor · kGravityAmt times how much it faces up;
// nothing in the air, one more while climbing or mantling. TRUE when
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
        // Object contacts: an OBB's face normal, else the normal between
        // the two.
        for (j = 0; j < sub->numObj; ++j) {
            const sPhysObjContact *c = &sub->obj[j];
            mxs_vector n;

            if (c->model->type[0] == kPMT_OBB)
                PhysOBBGetNormal(c->model, c->subModId, &n);
            else
                PhysGetObjsNorm(model, i, c->model, c->subModId, &n);
            dp = n.x * kGravityDir.x + n.y * kGravityDir.y + n.z * kGravityDir.z;
            *friction += kFrictionFactor * (dp < 0 ? -dp : 0) * kGravityAmt;
        }
    }
    // Climbing or mantling the player holds on (texture climbability,
    // GetObjClimbability, is left out: Thief's textures have none).
    if (model->climbingObj != OBJ_NULL || PhysModelIsMantling(model))
        *friction += kFrictionFactor * kGravityAmt;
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

// PhysPlayerJump's jump: with friction under the player.
static void PlayerJumpVelocity(sPhysModel *model, float jumpSpeed)
{
    mxs_vector velocity;
    float friction, dp;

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

// Dromed.exe 0x0052DE00 (PhysPlayerJump): with friction under the player
// (more than 0.5), the level part of its velocity times 1.4 plus
// jumpSpeed up, times the friction when that is at most 1; the player
// leaves the ground in the jump mode. Then a climbing player lets go
// (BreakClimb, jumping) or grabs what he touches (CheckClimb), and a
// mantling one stops (BreakMantle) or checks for a ledge (CheckMantle).
// Water is not in the port yet.
void PhysPlayerJump(float jumpSpeed)
{
    sPhysModel *model = g_pPlayerModel;

    if (model == NULL)
        return;
    PlayerJumpVelocity(model, jumpSpeed);
    if (model->climbingObj == OBJ_NULL)
        CheckClimb(model);
    else
        BreakClimb(model, TRUE, FALSE);
    if (PhysModelIsMantling(model))
        BreakMantle(model);
    else
        CheckMantle(model);
}

// PhysObjOnGround (physapi.cpp): a terrain or object contact of any
// submodel faces up.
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
        for (j = 0; j < sub->numObj; ++j) {
            mxs_vector n;

            PhysGetObjsNorm(model, i, sub->obj[j].model, sub->obj[j].subModId, &n);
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
    return ObjModel(obj) != NULL || (obj != OBJ_NULL && PhysModelsGet(obj) != NULL);
}

// Dromed.exe 0x0052A1A0
void PhysGetSubModLocation(ObjID obj, int subModId, mxs_vector *loc)
{
    sPhysModel *model = ObjModel(obj);
    sPhysObjModel *objModel;

    if (model != NULL && subModId >= 0 && subModId < model->numSubModels) {
        *loc = model->sub[subModId].pos.loc.vec;
        return;
    }
    objModel = model == NULL && obj != OBJ_NULL ? PhysModelsGet(obj) : NULL;
    if (objModel != NULL && subModId >= 0 && subModId < objModel->numSubModels) {
        *loc = objModel->subLoc[subModId];
        return;
    }
    loc->x = loc->y = loc->z = 0;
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

// Dromed.exe 0x0052A600: the model and every submodel; an object's model
// wakes up (cPhysDynData::SetVelocity, then SetSleep(FALSE)).
void PhysSetVelocity(ObjID obj, const mxs_vector *velocity)
{
    sPhysModel *model = ObjModel(obj);
    sPhysObjModel *objModel;
    int i;

    if (model != NULL) {
        model->velocity = *velocity;
        for (i = 0; i < model->numSubModels; ++i) {
            if (model->sub[i].springTension <= 0.0f)
                model->sub[i].velocity = *velocity;
        }
        return;
    }
    objModel = obj != OBJ_NULL ? PhysModelsGet(obj) : NULL;
    if (objModel != NULL && !PhysSetObjModelVelocity(objModel, *velocity))
        ThiefLog("physics: obj %ld cannot move by itself, velocity not set", (long)obj);
}

// Dromed.exe 0x0052A6F0: zero without a model.
void PhysGetVelocity(ObjID obj, mxs_vector *velocity)
{
    sPhysModel *model = ObjModel(obj);

    velocity->x = velocity->y = velocity->z = 0;
    if (model != NULL)
        *velocity = model->velocity;
    else if (obj != OBJ_NULL)
        PhysGetObjVelocity(obj, velocity);
}

int PhysGetObjVelocity(ObjID obj, mxs_vector *velocity)
{
    sPhysObjModel *objModel = PhysModelsGet(obj);

    if (objModel == NULL)
        return FALSE;
    *velocity = objModel->dyn != NULL && objModel->awake ? objModel->dyn->velocity : objModel->velocity;
    return TRUE;
}

// Dromed.exe 0x0052C630: the model's m_gravity (1 is kGravityAmt), then
// UpdatePhysProperty (the PhysAttr property; port: not written back).
void PhysSetGravity(ObjID obj, float gravity)
{
    sPhysModel *model = ObjModel(obj);
    sPhysObjModel *objModel;

    if (model != NULL) {
        model->gravity = gravity;
        return;
    }
    objModel = obj != OBJ_NULL ? PhysModelsGet(obj) : NULL;
    if (objModel == NULL)
        return;
    objModel->gravity = gravity;
    if (objModel->dyn != NULL)
        objModel->dyn->gravity = gravity;
}

// Dromed.exe 0x0052C6A0: 0 without a model.
float PhysGetGravity(ObjID obj)
{
    sPhysModel *model = ObjModel(obj);
    sPhysObjModel *objModel;

    if (model != NULL)
        return model->gravity;
    objModel = obj != OBJ_NULL ? PhysModelsGet(obj) : NULL;
    return objModel != NULL ? objModel->gravity : 0.0f;
}

// launchProjectile's physics (gunproj.cpp, Dromed.exe 0x004BF1D0): the
// projectile at the launch point with the launcher's facing, its velocity
// along the facing's x axis times power plus the added velocity. The
// projectile's creation, the firer link and the weapon's properties are
// step 5's.
int PhysLaunchObject(ObjID obj, const mxs_vector *pos, const mxs_angvec *facing, float power, const mxs_vector *addVel)
{
    sPhysObjModel *objModel = obj != OBJ_NULL ? PhysModelsGet(obj) : NULL;
    mxs_vector m[3], velocity;

    if (objModel == NULL)
        return FALSE;
    PhysAngToMat(facing, m);
    velocity.x = m[0].x * power + addVel->x;
    velocity.y = m[0].y * power + addVel->y;
    velocity.z = m[0].z * power + addVel->z;
    PhysPlaceObjModel(objModel, *pos, facing);
    return PhysSetObjModelVelocity(objModel, velocity);
}

void PhysCreateDefaultPlayerObj(ObjID obj)
{
    Position *pos = ObjPosGet(obj);

    if (pos == NULL || obj != gPlayerObj)
        return;
    PhysCreateDefaultPlayer(pos->loc.vec, pos->fac.tz * (360.0f / 65536.0f));
}

// Dromed.exe 0x0052B310 (PhysObjValidPos): the model's location moved by
// delta in a cell, and each submodel so moved: a sphere clear of the
// world's solid polygons (SphrSphereInWorld), a point in a cell.
int PhysObjValidPos(const sPhysModel *model, const mxs_vector *delta)
{
    static const mxs_vector kZero = { 0, 0, 0 };
    Location loc;
    int i;

    if (model == NULL)
        return FALSE;
    if (delta == NULL)
        delta = &kZero;
    loc.vec.x = model->pos.loc.vec.x + delta->x;
    loc.vec.y = model->pos.loc.vec.y + delta->y;
    loc.vec.z = model->pos.loc.vec.z + delta->z;
    loc.cell = loc.hint = CELL_INVALID;
    if (ComputeCellForLocation(&loc) == CELL_INVALID)
        return FALSE;
    for (i = 0; i < model->numSubModels; ++i) {
        const sPhysSubModel *sub = &model->sub[i];

        loc.vec.x = sub->pos.loc.vec.x + delta->x;
        loc.vec.y = sub->pos.loc.vec.y + delta->y;
        loc.vec.z = sub->pos.loc.vec.z + delta->z;
        loc.cell = loc.hint = CELL_INVALID;
        if (sub->type == kPMT_Sphere || (sub->type == kPMT_SphereHat && i == 0)) {
            if (!SphrSphereInWorld(&loc, sub->radius, 0))
                return FALSE;
        } else if (sub->type == kPMT_Point) {
            if (ComputeCellForLocation(&loc) == CELL_INVALID)
                return FALSE;
        }
    }
    return TRUE;
}

// Dromed.exe 0x00529DA0 (PhysSetModLocation): the model at loc, its
// submodels at their offsets (the player's with the motion's) turned by
// its heading. Port: their ends with them, so that the rest of a frame
// does not carry them back (1.37 leaves them; its collisions of the frame
// are then resolved from there).
void PhysSetModLocation(sPhysModel *model, const mxs_vector &loc)
{
    float h = model->heading * (3.14159265f / 180.0f), c = cosf(h), sn = sinf(h);
    int i;

    PhysSetLocation(&model->pos.loc, loc);
    model->pos.end.vec = model->pos.target.vec = loc;
    for (i = 0; i < model->numSubModels; ++i) {
        sPhysSubModel *sub = &model->sub[i];
        mxs_vector offset = sub->offset, motion, at;

        if (PhysIsPlayerModel(model)) {
            PlayerMotionGetOffset(i, &motion);
            offset.x += motion.x;
            offset.y += motion.y;
            offset.z += motion.z;
        }
        at.x = loc.x + c * offset.x - sn * offset.y;
        at.y = loc.y + sn * offset.x + c * offset.y;
        at.z = loc.z + offset.z;
        PhysSetLocation(&sub->pos.loc, at);
        sub->pos.end.vec = sub->pos.target.vec = at;
    }
}
