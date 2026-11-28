// Thief PPC: src\doorphys.cpp (Dromed.exe module doorphys.obj): the
// doors' physics (doorphys.h).
//
// - A rot door turns about its axis (in its closed facing, base_angle) at
//   base_speed rad/s, the other way when clockwise, about the hinge its
//   model's centre of gravity puts it on; a trans door slides along its
//   axis at base_speed. The model is controlled by a rotational velocity
//   or a velocity until it crosses a limit (phcore.cpp MoveObjModel).
// - The limits (UpdateDoorPhysics, the listeners at load): a rot door's
//   planes at its open angle and at its closed facing, a trans door's at
//   its open and closed locations. Their callbacks put the door exactly
//   at its open or closed place (GenerateBaseDoorLocations), make it
//   location and rotation controlled again (a closed door is a wall to
//   the player, phcore.cpp ConstrainFromObjects) and set its status.
// - Every status change sends the door "DoorOpen", "DoorClose",
//   "DoorOpening", "DoorClosing" or "DoorHalt" (sDoorMsg: the new and the
//   old action) at once.
//
// Left out (each logged once): the sound and vision blocking of closed
// doors (AddDoorBlocking, RemoveDoorBlocking: the sound propagation and
// the portal renderer's blocked portals are not ported), the door's rooms
// (GenerateDoorRooms: room1/room2 stay as saved), the slam functions
// (DoorSlamOpen/Closed: editor commands), the physics properties' update
// (UpdatePhysProperty) and default OBBs for doors without a model.

#include "doorphys.h"

#include <string.h>

#include "appagg.h"
#include "doorprop.h"
#include "drscrpt.h"
#include "objpos.h"
#include "phmod.h"
#include "propman.h"
#include "property.h"
#include "scrptapi.h"
#include "thief_platform.h"

static void LogOnce(int *done, const char *what)
{
    if (!*done) {
        *done = TRUE;
        ThiefLogAlways("doors: %s not ported (left out)", what);
    }
}

// Dromed.exe 0x004B7770, 0x004B7820, 0x004B7460
static void RemoveDoorBlocking(ObjID)
{
    static int s_bLogged;

    LogOnce(&s_bLogged, "sound and vision blocking (RemoveDoorBlocking/AddDoorBlocking)");
}

static void AddDoorBlocking(ObjID obj)
{
    RemoveDoorBlocking(obj);
}

static void GenerateDoorRooms(ObjID)
{
    static int s_bLogged;

    LogOnce(&s_bLogged, "GenerateDoorRooms (room1/room2 kept as saved)");
}

void PhysRegisterOBBDefault(ObjID obj)
{
    ThiefLogAlways("doors: obj %ld has no physics model (PhysRegisterOBBDefault not ported)", (long)obj);
}

static void AngToMat(const mxs_angvec *a, mxs_vector m[3])
{
    PhysAngToMat(a, m);
}

static mxs_vector MatVec(const mxs_vector m[3], const mxs_vector &v)
{
    mxs_vector r = { m[0].x * v.x + m[1].x * v.y + m[2].x * v.z, m[0].y * v.x + m[1].y * v.y + m[2].y * v.z,
                     m[0].z * v.x + m[1].z * v.y + m[2].z * v.z };

    return r;
}

// a·b as columns.
static void MatMul(const mxs_vector a[3], const mxs_vector b[3], mxs_vector out[3])
{
    int i;

    for (i = 0; i < 3; ++i)
        out[i] = MatVec(a, b[i]);
}

static mxs_ang DegToAng(float degrees)
{
    return (mxs_ang)(int)(degrees * (65536.0f / 360.0f));
}

// The status's door message action (sDoorMsg::eDoorAction).
static int StatusAction(int status)
{
    switch (status) {
    case kDoorClosed:
        return sDoorMsg::kClose;
    case kDoorOpen:
        return sDoorMsg::kOpen;
    case kDoorClosing:
        return sDoorMsg::kClosing;
    case kDoorOpening:
        return sDoorMsg::kOpening;
    default:
        return sDoorMsg::kHalt;
    }
}

// Dromed.exe 0x004B5EE0 (SendDoorMessages): the message of the new status,
// sent to the door at once.
static void SendDoorMessages(ObjID obj, int status, int oldStatus)
{
    IScriptMan *scriptMan = AppGetObj(IScriptMan);
    sDoorMsg msg(obj, (sDoorMsg::eDoorAction)StatusAction(status), (sDoorMsg::eDoorAction)StatusAction(oldStatus));

    ThiefLog("doors: obj %ld %s (was status %d)", (long)obj, msg.message, oldStatus);
    scriptMan->SendMessage(&msg, NULL);
    SafeRelease(scriptMan);
}

static int PropRelevant(const char *name, ObjID obj)
{
    IPropertyManager *propMan = AppGetObj(IPropertyManager);
    IProperty *prop = propMan->GetPropertyNamed(name);
    int relevant = prop != NULL && prop->GetID() != PROPID_NULL && prop->IsRelevant(obj);

    SafeRelease(prop);
    propMan->Release();
    return relevant;
}

// Dromed.exe 0x004B78E0: the model's door flag, without a model the
// door properties.
int IsDoor(ObjID obj)
{
    const sPhysObjModel *model = PhysModelsGet(obj);

    if (model != NULL)
        return (model->flags & kPMF_Door) != 0;
    return ObjHasRotDoor(obj) || ObjHasTransDoor(obj);
}

// Dromed.exe 0x004B6BC0. Port: kDoorNoDoor for an object without a door
// value (1.37 asserts).
int GetDoorStatus(ObjID obj)
{
    const sDoorProp *prop = GetDoorProperty(obj);

    return prop != NULL ? prop->status : kDoorNoDoor;
}

// Dromed.exe 0x004B79D0
float GetDoorPushMass(ObjID obj)
{
    const sDoorProp *prop = GetDoorProperty(obj);

    return prop != NULL ? prop->push_mass : 0;
}

// Dromed.exe 0x004B79F0
int DoorHardLimits(ObjID obj)
{
    const sDoorProp *prop = GetDoorProperty(obj);

    return prop != NULL ? prop->hard_limits : FALSE;
}

// The callbacks: the model put at its end, held there, asleep.
static void StopAt(sPhysObjModel *model, const mxs_vector &loc, const mxs_angvec *fac)
{
    if (fac != NULL)
        PhysObjSetRotation(model, fac);
    PhysObjSetLocation(model, loc);
    PhysObjStopControl(model);
    ObjPosUpdate(model->obj, &model->pos.loc.vec, &model->pos.fac);
}

// Dromed.exe 0x004B5D90: not while closing; the open facing and location.
int RotDoorOpenCallback(ObjID obj)
{
    sPhysObjModel *model = PhysModelsGet(obj);
    sDoorProp *prop = GetDoorProperty(obj);
    int old;

    if (model == NULL || prop == NULL || prop->status == kDoorClosing)
        return FALSE;
    StopAt(model, prop->base_open_location, &prop->base_open_facing);
    old = prop->status;
    SendDoorMessages(obj, kDoorOpen, old);
    prop->status = kDoorOpen;
    DoorPropSet(obj, prop, TRUE);
    return DoorHardLimits(obj);
}

// Dromed.exe 0x004B60B0: not while opening; the closed facing and
// location, the blocking back.
int RotDoorCloseCallback(ObjID obj)
{
    sPhysObjModel *model = PhysModelsGet(obj);
    sDoorProp *prop = GetDoorProperty(obj);
    int old;

    if (model == NULL || prop == NULL || prop->status == kDoorOpening)
        return FALSE;
    StopAt(model, prop->base_closed_location, &prop->base_closed_facing);
    old = prop->status;
    SendDoorMessages(obj, kDoorClosed, old);
    prop->status = kDoorClosed;
    DoorPropSet(obj, prop, TRUE);
    AddDoorBlocking(obj);
    return DoorHardLimits(obj);
}

// Dromed.exe 0x004B6210: not while closing; the open location. The set
// goes to the listener (the limits from there).
int TransDoorOpenCallback(ObjID obj)
{
    sPhysObjModel *model = PhysModelsGet(obj);
    sDoorProp *prop = GetDoorProperty(obj);
    int old;

    if (model == NULL || prop == NULL || prop->status == kDoorClosing)
        return FALSE;
    StopAt(model, prop->base_open_location, NULL);
    old = prop->status;
    SendDoorMessages(obj, kDoorOpen, old);
    prop->status = kDoorOpen;
    DoorPropSet(obj, prop, FALSE);
    return TRUE;
}

// Dromed.exe 0x004B6330
int TransDoorClosedCallback(ObjID obj)
{
    sPhysObjModel *model = PhysModelsGet(obj);
    sDoorProp *prop = GetDoorProperty(obj);
    int old;

    if (model == NULL || prop == NULL || prop->status == kDoorOpening)
        return FALSE;
    StopAt(model, prop->base_closed_location, NULL);
    old = prop->status;
    SendDoorMessages(obj, kDoorClosed, old);
    prop->status = kDoorClosed;
    DoorPropSet(obj, prop, FALSE);
    AddDoorBlocking(obj);
    return TRUE;
}

// The velocity of a door starting to move: a rot door's turn about its
// axis in the closed facing, a trans door's slide along its axis
// (cPhysCtrlData::SetControlVelocity: in the model's facing).
static void StartMoving(sPhysObjModel *model, const sDoorProp *prop, float sign)
{
    mxs_vector m[3], v = { 0, 0, 0 };
    float speed = prop->base_speed * sign;

    if (prop->type == kDoorRot) {
        if (prop->clockwise)
            speed = -speed;
        AngToMat(&prop->base_angle, m);
        (&v.x)[prop->axis] = speed;
        PhysObjControlRotationalVelocity(model, MatVec(m, v));
        return;
    }
    AngToMat(&model->pos.fac, m);
    (&v.x)[prop->axis] = speed;
    PhysObjControlVelocity(model, MatVec(m, v));
}

// Dromed.exe 0x004B6650 (DoorStartOpening; 1.37 starts even a door that
// is open): the message, the status, the velocity. A trans door's value
// goes through its listener (its limits from where it is now); its
// gravity and friction (PhysSetGravity 0, base friction) are left out
// with the objects' dynamics.
static int DoorStartOpening(ObjID obj)
{
    sPhysObjModel *model = PhysModelsGet(obj);
    sDoorProp *prop = GetDoorProperty(obj);

    if (model == NULL || prop == NULL) {
        ThiefLogAlways("doors: obj %ld has no physics model", (long)obj);
        return FALSE;
    }
    SendDoorMessages(obj, kDoorOpening, prop->status);
    prop->status = kDoorOpening;
    DoorPropSet(obj, prop, prop->type == kDoorRot);
    StartMoving(model, prop, prop->type == kDoorRot || prop->open > prop->closed ? 1.0f : -1.0f);
    RemoveDoorBlocking(obj);
    return TRUE;
}

// Dromed.exe 0x004B6810 (DoorStartClosing)
static int DoorStartClosing(ObjID obj)
{
    sPhysObjModel *model = PhysModelsGet(obj);
    sDoorProp *prop = GetDoorProperty(obj);

    if (model == NULL || prop == NULL) {
        ThiefLogAlways("doors: obj %ld has no physics model", (long)obj);
        return FALSE;
    }
    SendDoorMessages(obj, kDoorClosing, prop->status);
    prop->status = kDoorClosing;
    DoorPropSet(obj, prop, prop->type == kDoorRot);
    StartMoving(model, prop, prop->type == kDoorRot || prop->open > prop->closed ? -1.0f : 1.0f);
    return TRUE;
}

// Dromed.exe 0x004B69A0: toggling opens a closed, closing or halted door
// and closes an open or opening one.
int DoorPhysActivate(ObjID obj, int action)
{
    if (PhysModelsGet(obj) == NULL || GetDoorProperty(obj) == NULL) {
        ThiefLogAlways("doors: obj %ld is no door with a physics model", (long)obj);
        return FALSE;
    }
    switch (action) {
    case DOORPHYS_TOGGLE:
        switch (GetDoorStatus(obj)) {
        case kDoorClosed:
        case kDoorClosing:
        case kDoorHalt:
            return DoorStartOpening(obj);
        case kDoorOpen:
        case kDoorOpening:
            return DoorStartClosing(obj);
        }
        return FALSE;
    case DOORPHYS_OPEN:
        return DoorStartOpening(obj);
    case DOORPHYS_CLOSE:
        return DoorStartClosing(obj);
    }
    return FALSE;
}

// Dromed.exe 0x004B6AD0: a moving door stops where it is (halted).
void DoorPhysAbort(ObjID obj)
{
    static const mxs_vector zero = { 0, 0, 0 };
    sPhysObjModel *model = PhysModelsGet(obj);
    sDoorProp *prop = GetDoorProperty(obj);
    int old;

    if (model == NULL || prop == NULL || prop->status == kDoorClosed || prop->status == kDoorOpen)
        return;
    model->ctrlType &= ~(kPCT_VelControl | kPCT_RotVelControl);
    model->ctrlVelocity = zero;
    model->ctrlRotVelocity = zero;
    model->velocity = zero;
    PhysSetObjModelMoving(model, FALSE);
    old = prop->status;
    SendDoorMessages(obj, kDoorHalt, old);
    prop->status = kDoorHalt;
    DoorPropSet(obj, prop, prop->type == kDoorRot);
}

// Dromed.exe 0x004B6C00: the base (the facing or location along the
// axis) and, for a closed door, its closed facing and location from its
// position; the open and closed places, the rooms, the physics.
void UpdateDoorBrush(ObjID obj)
{
    sDoorProp *prop = GetDoorProperty(obj);
    const Position *pos = ObjPosGet(obj);

    if (prop == NULL || pos == NULL)
        return;
    if (prop->type == kDoorRot) {
        const mxs_ang *fac = &pos->fac.tx;

        prop->base = fac[prop->axis] * (360.0f / 65536.0f);
    } else
        prop->base = (&pos->loc.vec.x)[prop->axis];
    if (prop->status == kDoorClosed) {
        prop->base_angle = pos->fac;
        prop->base_location = pos->loc.vec;
    }
    RemoveDoorBlocking(obj);
    GenerateBaseDoorLocations(obj);
    GenerateDoorRooms(obj);
    UpdateDoorPhysics(obj);
    if (prop->status == kDoorClosed)
        AddDoorBlocking(obj);
}

// Dromed.exe 0x004B6CF0: the model is a door's; without a PhysControl
// value it is held where it is, without PhysAttr a rot door about z gets
// its centre of gravity half its x edge out; the limits again.
void UpdateDoorPhysics(ObjID obj)
{
    sPhysObjModel *model = PhysModelsGet(obj);
    sDoorProp *prop = GetDoorProperty(obj);

    if (model == NULL) {
        ThiefLogAlways("doors: obj %ld: door has no physics model", (long)obj);
        return;
    }
    model->flags |= kPMF_Door;
    if (prop == NULL)
        return;
    if (!PropRelevant("PhysType", obj))
        PhysRegisterOBBDefault(obj);
    if (!PropRelevant("PhysControl", obj))
        model->ctrlType |= kPCT_LocControl | kPCT_RotControl;
    if (!PropRelevant("PhysAttr", obj) && prop->type == kDoorRot && prop->axis == 2)
        model->cog.x = model->edgeLen.x * 0.5f;
    if (prop->type == kDoorRot) {
        PhysClearAngleLimits(model);
        // 1.37: from the model's facing, the open plane at the open angle
        // when closed, else at the facing and the closed plane back at the
        // closed facing; the port takes both from the closed facing.
        if (prop->status == kDoorClosed) {
            PhysAddAngleLimit(model, &model->pos.fac, prop->axis, (int)prop->open, RotDoorOpenCallback);
            PhysAddAngleLimit(model, &model->pos.fac, prop->axis, 0, RotDoorCloseCallback);
        } else {
            PhysAddAngleLimit(model, &prop->base_angle, prop->axis, (int)prop->open, RotDoorOpenCallback);
            PhysAddAngleLimit(model, &prop->base_angle, prop->axis, 0, RotDoorCloseCallback);
        }
    } else if (prop->type == kDoorTrans) {
        PhysClearTransLimits(model);
        PhysAddTransLimit(model, prop->base_open_location, TransDoorOpenCallback);
        PhysAddTransLimit(model, prop->base_closed_location, TransDoorClosedCallback);
    }
}

// Dromed.exe 0x004B7000: a rot door's open and closed facings (its
// closed facing turned by the open and closed angles about its axis,
// one unit back towards the inside) and locations (its base location
// moved as the centre of gravity turns with it); a trans door's, at rest,
// from where it is, the other one its open minus closed distance along
// its axis away.
void GenerateBaseDoorLocations(ObjID obj)
{
    sPhysObjModel *model = PhysModelsGet(obj);
    sDoorProp *prop = GetDoorProperty(obj);

    if (model == NULL || prop == NULL)
        return;
    if (prop->type == kDoorRot) {
        mxs_angvec openRel = { 0, 0, 0 }, closedRel = { 0, 0, 0 };
        mxs_vector base[3], rel[3], both[3], cog, turned;

        (&openRel.tx)[prop->axis] = DegToAng(prop->open);
        (&closedRel.tx)[prop->axis] = DegToAng(prop->closed);
        AngToMat(&prop->base_angle, base);
        cog = MatVec(base, model->cog);

        AngToMat(&openRel, rel);
        MatMul(base, rel, both);
        turned = MatVec(both, model->cog);
        prop->base_open_location.x = prop->base_location.x + turned.x - cog.x;
        prop->base_open_location.y = prop->base_location.y + turned.y - cog.y;
        prop->base_open_location.z = prop->base_location.z + turned.z - cog.z;
        (&openRel.tx)[prop->axis] += prop->clockwise ? 1 : -1;
        AngToMat(&openRel, rel);
        MatMul(base, rel, both);
        PhysMatToAng(both, &prop->base_open_facing);

        AngToMat(&closedRel, rel);
        MatMul(base, rel, both);
        turned = MatVec(both, model->cog);
        prop->base_closed_location.x = prop->base_location.x + turned.x - cog.x;
        prop->base_closed_location.y = prop->base_location.y + turned.y - cog.y;
        prop->base_closed_location.z = prop->base_location.z + turned.z - cog.z;
        (&closedRel.tx)[prop->axis] += prop->clockwise ? -1 : 1;
        AngToMat(&closedRel, rel);
        MatMul(base, rel, both);
        PhysMatToAng(both, &prop->base_closed_facing);
        return;
    }
    if (prop->type == kDoorTrans && (prop->status == kDoorClosed || prop->status == kDoorOpen)) {
        const Position *pos = ObjPosGet(obj);
        mxs_vector m[3], d = { 0, 0, 0 }, w;

        if (pos == NULL)
            return;
        prop->base_closed_location = prop->base_open_location = model->pos.loc.vec;
        AngToMat(&pos->fac, m);
        if (prop->status == kDoorClosed) {
            (&d.x)[prop->axis] = prop->open - prop->closed;
            w = MatVec(m, d);
            prop->base_open_location.x += w.x;
            prop->base_open_location.y += w.y;
            prop->base_open_location.z += w.z;
        } else {
            (&d.x)[prop->axis] = prop->closed - prop->open;
            w = MatVec(m, d);
            prop->base_closed_location.x += w.x;
            prop->base_closed_location.y += w.y;
            prop->base_closed_location.z += w.z;
        }
    }
}
