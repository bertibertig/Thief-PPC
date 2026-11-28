// Thief PPC: src\doorprop.cpp (Dromed.exe module doorprop.obj): the door
// properties RotDoor and TransDoor (doorprop.h), list stores of their
// values, and their listeners, which keep a door's physics in step with
// its value (doorphys.cpp):
//
// - the post-load pass (load bit): an open, opening or closing rot door
//   gets its angle limits from its closed facing; a trans door its
//   location limits from where it is;
// - a new value (set without modify) gets the defaults; a set value
//   (with modify: the post-load pass of a closed rot door) its physics
//   and its base positions (UpdateDoorBrush);
// - a changed value: axis and status clamped, a rot door's angles
//   brought into 0..360, the physics and base locations made again.
//
// rot_door_lock (0x007DBC38) and its TransDoor twin (0x007DBC3C) keep the
// listeners out of the sets the door code makes itself.

#include "doorprop.h"

#include <string.h>

#include "dataops_.h"
#include "doorphys.h"
#include "phmod.h"
#include "propert_.h"
#include "propface.h"
#include "propstor.h"
#include "thief_platform.h"

DECLARE_TYPED_PROPERTY(IRotDoorProperty, sDoorProp *);
DECLARE_TYPED_PROPERTY(ITransDoorProperty, sDoorProp *);
// LG's interface IDs (0x00687740, 0x00687750 in 1.37).
DEFINE_LG_GUID(IID_IRotDoorProperty, 0xDE);
DEFINE_LG_GUID(IID_ITransDoorProperty, 0xE2);

// Dromed.exe 0x006C8800, 0x006C8B88
static const sPropertyDesc kRotDoorDesc = { "RotDoor", (ePropertyFlags)0x11, NULL, 1, 0, { NULL, NULL, NULL }, 0 };
static const sPropertyDesc kTransDoorDesc = { "TransDoor", (ePropertyFlags)0x11, NULL, 1, 0, { NULL, NULL, NULL }, 0 };

#define kTransDoorBytes 94
#define kRotDoorBytes 110

static int s_bRotDoorLock;   // 0x007DBC38 rot_door_lock
static int s_bTransDoorLock; // 0x007DBC3C

// ---------------------------------------------------------------------
// The values on disk, field by field.

static int ReadInt(IDataOpsFile *file)
{
    uchar b[4];

    memset(b, 0, sizeof(b));
    file->Read(b, 4);
    return (int)ThiefReadLE32(b);
}

static float ReadFloat(IDataOpsFile *file)
{
    uint u = (uint)ReadInt(file);
    float f;

    memcpy(&f, &u, 4);
    return f;
}

static void ReadVector(IDataOpsFile *file, mxs_vector *v)
{
    v->x = ReadFloat(file);
    v->y = ReadFloat(file);
    v->z = ReadFloat(file);
}

static void ReadAngvec(IDataOpsFile *file, mxs_angvec *a)
{
    uchar b[6];

    memset(b, 0, sizeof(b));
    file->Read(b, 6);
    a->tx = ThiefReadLE16(b);
    a->ty = ThiefReadLE16(b + 2);
    a->tz = ThiefReadLE16(b + 4);
}

static void WriteInt(IDataOpsFile *file, int value)
{
    uchar b[4];

    ThiefWriteLE32(b, (uint)value);
    file->Write(b, 4);
}

static void WriteFloat(IDataOpsFile *file, float value)
{
    uint u;

    memcpy(&u, &value, 4);
    WriteInt(file, (int)u);
}

static void WriteVector(IDataOpsFile *file, const mxs_vector *v)
{
    WriteFloat(file, v->x);
    WriteFloat(file, v->y);
    WriteFloat(file, v->z);
}

static void WriteAngvec(IDataOpsFile *file, const mxs_angvec *a)
{
    uchar b[6];

    ThiefWriteLE16(b, a->tx);
    ThiefWriteLE16(b + 2, a->ty);
    ThiefWriteLE16(b + 4, a->tz);
    file->Write(b, 6);
}

// The fields both properties have (cTransDoorOps::Read, Dromed.exe
// 0x004B8210, is all of it): push_mass from version 1000 on.
static void ReadCommon(sDoorProp *prop, IDataOpsFile *file, int version)
{
    prop->type = ReadInt(file);
    prop->closed = ReadFloat(file);
    prop->open = ReadFloat(file);
    prop->base_speed = ReadFloat(file);
    prop->axis = ReadInt(file);
    prop->status = ReadInt(file);
    prop->hard_limits = ReadInt(file);
    prop->sound_blocking = ReadFloat(file);
    prop->vision_blocking = ReadInt(file);
    prop->push_mass = version < 1000 ? 25.0f : ReadFloat(file);
    ReadVector(file, &prop->base_closed_location);
    ReadVector(file, &prop->base_open_location);
    ReadVector(file, &prop->base_location);
    ReadAngvec(file, &prop->base_angle);
    prop->base = ReadFloat(file);
    prop->room1 = ReadInt(file);
    prop->room2 = ReadInt(file);
}

static void WriteCommon(const sDoorProp *prop, IDataOpsFile *file)
{
    WriteInt(file, prop->type);
    WriteFloat(file, prop->closed);
    WriteFloat(file, prop->open);
    WriteFloat(file, prop->base_speed);
    WriteInt(file, prop->axis);
    WriteInt(file, prop->status);
    WriteInt(file, prop->hard_limits);
    WriteFloat(file, prop->sound_blocking);
    WriteInt(file, prop->vision_blocking);
    WriteFloat(file, prop->push_mass);
    WriteVector(file, &prop->base_closed_location);
    WriteVector(file, &prop->base_open_location);
    WriteVector(file, &prop->base_location);
    WriteAngvec(file, &prop->base_angle);
    WriteFloat(file, prop->base);
    WriteInt(file, prop->room1);
    WriteInt(file, prop->room2);
}

class cTransDoorOps : public cClassDataOps<sDoorProp> {
public:
    // Dromed.exe 0x004B8F10
    cTransDoorOps() : cClassDataOps<sDoorProp>(kDataOpsZeroNew) {}

    // Dromed.exe 0x004B8200
    virtual int Version() { return 1000; }
    virtual long BlockSize(sDatum) { return kTransDoorBytes; }
    virtual void OnFinalRelease() { delete this; }

    // Dromed.exe 0x004B8210
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int version)
    {
        if (value->value == NULL)
            *value = New();
        ReadCommon((sDoorProp *)value->value, file, version);
        return S_OK;
    }

    // Dromed.exe 0x004B8FD0 (cClassDataOps<sTransDoorProp>::Write: the
    // 94 bytes as they are).
    virtual HRESULT Write(sDatum value, IDataOpsFile *file)
    {
        WriteCommon((const sDoorProp *)value.value, file);
        return S_OK;
    }
};

class cRotDoorOps : public cClassDataOps<sDoorProp> {
public:
    // Dromed.exe 0x004B8E30
    cRotDoorOps() : cClassDataOps<sDoorProp>(kDataOpsZeroNew) {}

    // Dromed.exe 0x004B7AA0
    virtual int Version() { return 1001; }
    virtual long BlockSize(sDatum) { return kRotDoorBytes; }
    virtual void OnFinalRelease() { delete this; }

    // Dromed.exe 0x004B7AB0: the common fields, clockwise; the facings
    // from version 1001 on.
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int version)
    {
        sDoorProp *prop;

        if (value->value == NULL)
            *value = New();
        prop = (sDoorProp *)value->value;
        ReadCommon(prop, file, version);
        prop->clockwise = ReadInt(file);
        if (version > 1000) {
            ReadAngvec(file, &prop->base_closed_facing);
            ReadAngvec(file, &prop->base_open_facing);
        }
        return S_OK;
    }

    // Dromed.exe 0x004B8EF0 (cClassDataOps<sRotDoorProp>::Write)
    virtual HRESULT Write(sDatum value, IDataOpsFile *file)
    {
        const sDoorProp *prop = (const sDoorProp *)value.value;

        WriteCommon(prop, file);
        WriteInt(file, prop->clockwise);
        WriteAngvec(file, &prop->base_closed_facing);
        WriteAngvec(file, &prop->base_open_facing);
        return S_OK;
    }
};

typedef cGenericProperty<IRotDoorProperty, &IID_IRotDoorProperty, sDoorProp *> cRotDoorPropBase;
typedef cGenericProperty<ITransDoorProperty, &IID_ITransDoorProperty, sDoorProp *> cTransDoorPropBase;

class cRotDoorProp : public cRotDoorPropBase {
public:
    cRotDoorProp(const sPropertyDesc *desc, IPropertyStore *store) : cRotDoorPropBase(desc, store) {}

    // Dromed.exe 0x004B7D40
    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "sRotDoorProp", kRotDoorBytes };
        return &desc;
    }
};

class cTransDoorProp : public cTransDoorPropBase {
public:
    cTransDoorProp(const sPropertyDesc *desc, IPropertyStore *store) : cTransDoorPropBase(desc, store) {}

    // Dromed.exe 0x004B8470
    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "sTransDoorProp", kTransDoorBytes };
        return &desc;
    }
};

static cRotDoorProp *g_pRotDoorProperty;     // 0x007DBC30
static cTransDoorProp *g_pTransDoorProperty; // 0x007DBC34

// The listeners' defaults for a new value (rot: about z; trans: along x).
static void SetDefaults(sDoorProp *prop, int type)
{
    prop->axis = type == kDoorRot ? 2 : 0;
    prop->base_speed = 1.0f;
    prop->type = type;
    prop->vision_blocking = TRUE;
    prop->sound_blocking = 60.0f;
    prop->push_mass = 25.0f;
    prop->room1 = prop->room2 = -1;
}

// The rot listener's modify branch: an angle brought into 0..360 by
// steps of 360.
static float NormalizeDegrees(float a)
{
    while (a < 0)
        a += 360.0f;
    while (a >= 360.0f)
        a -= 360.0f;
    return a;
}

// Dromed.exe 0x004B7E90
static void RotDoorListener(sPropertyListenMsg *msg, PropListenerData)
{
    sDoorProp *prop = (sDoorProp *)msg->value.ptrval;

    if (prop == NULL || s_bRotDoorLock)
        return;
    if ((msg->type & kListenPropLoad) && prop->status != kDoorClosed) {
        sPhysObjModel *model = PhysModelsGet(msg->obj);

        if (model == NULL)
            return;
        // The limits from the closed facing (1.37 turns the object there
        // for AddAngleLimit and back).
        PhysClearAngleLimits(model);
        PhysAddAngleLimit(model, &prop->base_angle, prop->axis, (int)prop->open, RotDoorOpenCallback);
        PhysAddAngleLimit(model, &prop->base_angle, prop->axis, 0, RotDoorCloseCallback);
        return;
    }
    if (msg->type & kListenPropSet) {
        if (!(msg->type & kListenPropModify))
            SetDefaults(prop, kDoorRot);
        if (msg->obj > OBJ_NULL) {
            UpdateDoorPhysics(msg->obj);
            UpdateDoorBrush(msg->obj);
        }
        DoorPropSet(msg->obj, prop, TRUE);
        return;
    }
    if (msg->type & kListenPropModify) {
        if (prop->axis < 0 || prop->axis > 2)
            prop->axis = 2;
        if (prop->status < kDoorClosed || prop->status > kDoorOpening)
            prop->status = kDoorClosed;
        if (prop->open < 0 || prop->open >= 360.0f)
            prop->open = NormalizeDegrees(prop->open);
        if (prop->closed < 0 || prop->closed >= 360.0f)
            prop->closed = NormalizeDegrees(prop->closed);
        if (msg->obj > OBJ_NULL) {
            UpdateDoorPhysics(msg->obj);
            GenerateBaseDoorLocations(msg->obj);
        }
        DoorPropSet(msg->obj, prop, TRUE);
    }
}

// Dromed.exe 0x004B85C0
static void TransDoorListener(sPropertyListenMsg *msg, PropListenerData)
{
    sDoorProp *prop = (sDoorProp *)msg->value.ptrval;

    if (prop == NULL || s_bTransDoorLock)
        return;
    // PhysObjHasPhysics (port: the objects' models are PhysModelsGet's).
    if (msg->obj > OBJ_NULL && PhysModelsGet(msg->obj) == NULL && !(msg->type & kListenPropUnset))
        PhysRegisterOBBDefault(msg->obj);
    if (msg->type & kListenPropLoad) {
        sPhysObjModel *model = PhysModelsGet(msg->obj);

        if (model == NULL)
            return;
        PhysClearTransLimits(model);
        PhysAddTransLimit(model, prop->base_open_location, TransDoorOpenCallback);
        PhysAddTransLimit(model, prop->base_closed_location, TransDoorClosedCallback);
        return;
    }
    if (msg->type & kListenPropSet) {
        if (!(msg->type & kListenPropModify))
            SetDefaults(prop, kDoorTrans);
        if (msg->obj > OBJ_NULL) {
            UpdateDoorPhysics(msg->obj);
            UpdateDoorBrush(msg->obj);
        }
        DoorPropSet(msg->obj, prop, TRUE);
        return;
    }
    if (msg->type & kListenPropModify) {
        if (prop->axis < 0 || prop->axis > 2) {
            prop->axis = 2;
            DoorPropSet(msg->obj, prop, TRUE);
        }
        if (prop->status < kDoorClosed || prop->status > kDoorOpening) {
            prop->status = kDoorClosed;
            DoorPropSet(msg->obj, prop, TRUE);
        }
        if (msg->obj > OBJ_NULL) {
            GenerateBaseDoorLocations(msg->obj);
            UpdateDoorPhysics(msg->obj);
        }
    }
}

void DoorPropSet(ObjID obj, sDoorProp *prop, int locked)
{
    if (prop->type == kDoorRot && g_pRotDoorProperty != NULL) {
        int was = s_bRotDoorLock;

        s_bRotDoorLock = locked;
        g_pRotDoorProperty->Set(obj, prop);
        s_bRotDoorLock = was;
    } else if (g_pTransDoorProperty != NULL) {
        int was = s_bTransDoorLock;

        s_bTransDoorLock = locked;
        g_pTransDoorProperty->Set(obj, prop);
        s_bTransDoorLock = was;
    }
}

int ObjHasRotDoor(ObjID obj)
{
    return g_pRotDoorProperty != NULL && g_pRotDoorProperty->IsRelevant(obj);
}

int ObjHasTransDoor(ObjID obj)
{
    return g_pTransDoorProperty != NULL && g_pTransDoorProperty->IsRelevant(obj);
}

// Dromed.exe 0x004B7A60
sDoorProp *GetDoorProperty(ObjID obj)
{
    sDoorProp *prop = NULL;

    if (g_pRotDoorProperty != NULL && g_pRotDoorProperty->Get(obj, &prop))
        return prop;
    if (g_pTransDoorProperty != NULL && g_pTransDoorProperty->Get(obj, &prop))
        return prop;
    return NULL;
}

// Dromed.exe 0x004B7BF0: a list store, the listener for loads, sets and
// changes.
void RotDoorPropertyInit(void)
{
    IDataOps *ops = new cRotDoorOps;
    IPropertyStore *store = CreateGenericPropertyStore(kPropertyImplLlist, ops);

    g_pRotDoorProperty = new cRotDoorProp(&kRotDoorDesc, store);
    g_pRotDoorProperty->Listen(kListenPropModify | kListenPropSet | kListenPropLoad, RotDoorListener, NULL);
    ops->Release();
    SafeRelease(store);
}

// Dromed.exe 0x004B8320
void TransDoorPropertyInit(void)
{
    IDataOps *ops = new cTransDoorOps;
    IPropertyStore *store = CreateGenericPropertyStore(kPropertyImplLlist, ops);

    g_pTransDoorProperty = new cTransDoorProp(&kTransDoorDesc, store);
    g_pTransDoorProperty->Listen(kListenPropModify | kListenPropSet | kListenPropLoad, TransDoorListener, NULL);
    ops->Release();
    SafeRelease(store);
}

// Dromed.exe 0x004B7E40
void RotDoorPropertyTerm(void)
{
    SafeRelease(g_pRotDoorProperty);
}

// Dromed.exe 0x004B8570
void TransDoorPropertyTerm(void)
{
    SafeRelease(g_pTransDoorProperty);
}
