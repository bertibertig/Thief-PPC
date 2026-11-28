// Thief PPC: src\physics\phprop.cpp (Dromed.exe module phprop.obj), the
// physics' properties: "PhysType" (cPhysTypeProp: the model's type, its
// number of submodels, remove-on-sleep), whose load notification reads
// the mission's PHYS_SYSTEM block (the objects' models, physapi.cpp
// PhysRead); "PhysAttr" (cPhysAttrProp: gravity, mass, density,
// elasticity, friction, centre of gravity, rotation and rest axes,
// climbable sides, edge trigger), "PhysState" (cPhysStateProp: location,
// facing in degrees, velocity, rotational velocity), "PhysControl"
// (cPhysControlProp: the controls' kinds and velocities) and "PhysDims"
// (cPhysDimsProp: radii, offsets, the box's size, points against the
// terrain), each in a list store (Dromed.exe 0x005219B0), read field by
// field.
//
// Left out: the listeners that make or change a model when a value
// changes (PhysTypeListener ... PhysDimsListener, 0x00522740-0x00522860:
// the port's models are the saved ones of PHYS_SYSTEM, which already
// hold these values; PhysUpdateProperties does not write them back), the
// properties' sdescs (the editor's) and the save (PhysWrite).

#include "phmod.h"

#include <string.h>

#include "dataops_.h"
#include "dbasemsg.h"
#include "propert_.h"
#include "propface.h"
#include "propstor.h"
#include "tagfile.h"
#include "thief_platform.h"

// cPhysTypeProp (phprop.h): 12 bytes.
struct sPhysTypeProp {
    int type;              // ePhysModelType
    int num_submodels;
    int remove_on_sleep;
};

DECLARE_TYPED_PROPERTY(IPhysTypeProperty, sPhysTypeProp *);
DEFINE_LG_GUID(IID_IPhysTypeProperty, 0x34A);

// Dromed.exe 0x006D98A8
static const sPropertyDesc kPhysTypeDesc = { "PhysType", (ePropertyFlags)0x11, NULL, 1, 0, { NULL, NULL, NULL }, 0 };

static const TagFileTag kPhysSystemTag = { "PHYS_SYSTEM" };
static const TagVersion kPhysSystemVer = { 0, 1 };

// Dromed.exe 0x007E1034: the file PHYS_SYSTEM is read from.
static ITagFile *s_pPhysFile;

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

class cPhysTypeOps : public cClassDataOps<sPhysTypeProp> {
public:
    cPhysTypeOps() : cClassDataOps<sPhysTypeProp>(kDataOpsZeroNew, "3l") {}

    virtual int Version() { return 1001; }
    virtual void OnFinalRelease() { delete this; }

    // Dromed.exe 0x00521730: the type and count; before 1001 a word no
    // longer used, from 1000 on remove-on-sleep. Before 1000 the count
    // follows from the type (an OBB's six faces, a sphere hat's two).
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int version)
    {
        sPhysTypeProp *prop;

        if (value->value == NULL)
            *value = New();
        prop = (sPhysTypeProp *)value->value;
        prop->type = ReadInt(file);
        prop->num_submodels = ReadInt(file);
        if (version < 1001)
            (void)ReadInt(file);
        if (version >= 1000)
            prop->remove_on_sleep = ReadInt(file);
        else if (prop->type == 0)
            prop->num_submodels = 6;
        else if (prop->type == 2)
            prop->num_submodels = 2;
        prop->remove_on_sleep = prop->remove_on_sleep != 0;
        return S_OK;
    }
};

typedef cGenericProperty<IPhysTypeProperty, &IID_IPhysTypeProperty, sPhysTypeProp *> cPhysTypePropertyBase;

// cPhysAttrProp (phprop.h): 48 bytes.
struct sPhysAttrProp {
    float gravity;         // percent of kGravityAmt
    float mass, density, elasticity, base_friction;
    mxs_vector cog_offset;
    int rot_axes, rest_axes, climbable_sides;
    int edge_trigger;
};

// cPhysStateProp: 48 bytes.
struct sPhysStateProp {
    mxs_vector location;
    mxs_vector facing;     // degrees
    mxs_vector velocity;
    mxs_vector rot_velocity;
};

// cPhysControlProp: 40 bytes; type kPCP_* (1 axis velocity, 2 velocity,
// 4 rotational velocity, 8 location, 0x10 rotation).
struct sPhysControlProp {
    int type;
    mxs_vector axis_vel;
    mxs_vector vel;
    mxs_vector rot_vel;
};

// cPhysDimsProp: 48 bytes.
struct sPhysDimsProp {
    float radius[2];
    mxs_vector offset[2];
    mxs_vector size;
    int pt_vs_terrain;
};

DECLARE_TYPED_PROPERTY(IPhysAttrProperty, sPhysAttrProp *);
DECLARE_TYPED_PROPERTY(IPhysStateProperty, sPhysStateProp *);
DECLARE_TYPED_PROPERTY(IPhysControlProperty, sPhysControlProp *);
DECLARE_TYPED_PROPERTY(IPhysDimsProperty, sPhysDimsProp *);
DEFINE_LG_GUID(IID_IPhysAttrProperty, 0x34B);
DEFINE_LG_GUID(IID_IPhysStateProperty, 0x34C);
DEFINE_LG_GUID(IID_IPhysControlProperty, 0x34D);
DEFINE_LG_GUID(IID_IPhysDimsProperty, 0x34E);

// Dromed.exe 0x006D98E8, 0x006D9928, 0x006D9968, 0x006D99A8
static const sPropertyDesc kPhysAttrDesc = { "PhysAttr", (ePropertyFlags)0x11, NULL, 1, 0, { NULL, NULL, NULL }, 0 };
static const sPropertyDesc kPhysStateDesc = { "PhysState", (ePropertyFlags)0x11, NULL, 1, 0, { NULL, NULL, NULL }, 0 };
static const sPropertyDesc kPhysControlDesc = { "PhysControl", (ePropertyFlags)0x11, NULL, 1, 0, { NULL, NULL, NULL },
                                                0 };
static const sPropertyDesc kPhysDimsDesc = { "PhysDims", (ePropertyFlags)0x11, NULL, 1, 0, { NULL, NULL, NULL }, 0 };

class cPhysAttrOps : public cClassDataOps<sPhysAttrProp> {
public:
    cPhysAttrOps() : cClassDataOps<sPhysAttrProp>(kDataOpsZeroNew, "12l") {}

    virtual int Version() { return 1000; }
    virtual void OnFinalRelease() { delete this; }

    // Dromed.exe 0x005217D0: the twelve fields in order, the edge trigger
    // made a truth value.
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int version)
    {
        sPhysAttrProp *prop;

        (void)version;
        if (value->value == NULL)
            *value = New();
        prop = (sPhysAttrProp *)value->value;
        prop->gravity = ReadFloat(file);
        prop->mass = ReadFloat(file);
        prop->density = ReadFloat(file);
        prop->elasticity = ReadFloat(file);
        prop->base_friction = ReadFloat(file);
        ReadVector(file, &prop->cog_offset);
        prop->rot_axes = ReadInt(file);
        prop->rest_axes = ReadInt(file);
        prop->climbable_sides = ReadInt(file);
        prop->edge_trigger = ReadInt(file) != 0;
        return S_OK;
    }
};

class cPhysControlOps : public cClassDataOps<sPhysControlProp> {
public:
    cPhysControlOps() : cClassDataOps<sPhysControlProp>(kDataOpsZeroNew, "10l") {}

    virtual int Version() { return 1000; }
    virtual void OnFinalRelease() { delete this; }

    // Dromed.exe 0x00521880: from 1000 on the type and the three
    // velocities; before, a truth value per kind with the velocities in
    // between (axis velocity, velocity, rotational velocity, then
    // location and rotation).
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int version)
    {
        sPhysControlProp *prop;

        if (value->value == NULL)
            *value = New();
        prop = (sPhysControlProp *)value->value;
        if (version >= 1000) {
            prop->type = ReadInt(file);
            ReadVector(file, &prop->axis_vel);
            ReadVector(file, &prop->vel);
            ReadVector(file, &prop->rot_vel);
            return S_OK;
        }
        prop->type = 0;
        if (ReadInt(file))
            prop->type |= 0x01;
        ReadVector(file, &prop->axis_vel);
        if (ReadInt(file))
            prop->type |= 0x02;
        ReadVector(file, &prop->vel);
        if (ReadInt(file))
            prop->type |= 0x04;
        ReadVector(file, &prop->rot_vel);
        if (ReadInt(file))
            prop->type |= 0x08;
        if (ReadInt(file))
            prop->type |= 0x10;
        return S_OK;
    }
};

typedef cGenericProperty<IPhysAttrProperty, &IID_IPhysAttrProperty, sPhysAttrProp *> cPhysAttrProperty;
typedef cGenericProperty<IPhysStateProperty, &IID_IPhysStateProperty, sPhysStateProp *> cPhysStateProperty;
typedef cGenericProperty<IPhysControlProperty, &IID_IPhysControlProperty, sPhysControlProp *> cPhysControlProperty;
typedef cGenericProperty<IPhysDimsProperty, &IID_IPhysDimsProperty, sPhysDimsProp *> cPhysDimsProperty;

static cPhysAttrProperty *g_pPhysAttrProp;
static cPhysStateProperty *g_pPhysStateProp;
static cPhysControlProperty *g_pPhysControlProp;
static cPhysDimsProperty *g_pPhysDimsProp;

// A property of the ops in a list store.
template <class PROP>
static PROP *MakeProperty(const sPropertyDesc *desc, IDataOps *ops)
{
    IPropertyStore *store = CreateGenericPropertyStore(kPropertyImplLlist, ops);
    PROP *prop = new PROP(desc, store);

    ops->Release();
    SafeRelease(store);
    return prop;
}

// Dromed.exe 0x00521C60: PhysRead's reader over the block.
static void ReadPhysFile(void *buffer, unsigned size, unsigned count)
{
    s_pPhysFile->Read((char *)buffer, (int)(size * count));
}

// Dromed.exe 0x00521C80: PHYS_SYSTEM opened in the version it has to be.
static int OpenPhysBlock(ITagFile *file)
{
    TagVersion version = kPhysSystemVer;

    s_pPhysFile = file;
    if (file->OpenBlock(&kPhysSystemTag, &version) != 0)
        return FALSE;
    if (version.major != kPhysSystemVer.major || version.minor != kPhysSystemVer.minor) {
        file->CloseBlock();
        return FALSE;
    }
    return TRUE;
}

class cPhysTypeProperty : public cPhysTypePropertyBase {
public:
    cPhysTypeProperty(const sPropertyDesc *desc, IPropertyStore *store) : cPhysTypePropertyBase(desc, store) {}

    // Dromed.exe 0x005238D0
    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "cPhysTypeProp", sizeof(sPhysTypeProp) };
        return &desc;
    }

    // Dromed.exe 0x00521BA0: a load of concrete objects reads the models
    // (PhysRead), a save would write them (left out). The first
    // notification also hooks the property's listener in 1.37 (left out
    // with the models made from properties).
    virtual void Notify(ePropertyNotifyMsg msg, PropNotifyData data)
    {
        if (NOTIFY_MSG(msg) == kObjNotifyLoad && (msg & kObjPartConcrete) != 0 && OpenPhysBlock((ITagFile *)data)) {
            PhysRead(ReadPhysFile);
            ((ITagFile *)data)->CloseBlock();
        }
        s_pPhysFile = NULL;
        cPhysTypePropertyBase::Notify(msg, data);
    }
};

static cPhysTypeProperty *g_pPhysTypeProp;

// Dromed.exe 0x005219B0 (InitPhysicsProperties): PhysType, PhysAttr,
// PhysState, PhysControl, PhysDims (the listeners and sdescs are left
// out, see the top).
void InitPhysicsProperties(void)
{
    g_pPhysTypeProp = MakeProperty<cPhysTypeProperty>(&kPhysTypeDesc, new cPhysTypeOps);
    g_pPhysAttrProp = MakeProperty<cPhysAttrProperty>(&kPhysAttrDesc, new cPhysAttrOps);
    g_pPhysStateProp =
        MakeProperty<cPhysStateProperty>(&kPhysStateDesc, new cClassDataOps<sPhysStateProp>(kDataOpsZeroNew, "12l"));
    g_pPhysControlProp = MakeProperty<cPhysControlProperty>(&kPhysControlDesc, new cPhysControlOps);
    g_pPhysDimsProp =
        MakeProperty<cPhysDimsProperty>(&kPhysDimsDesc, new cClassDataOps<sPhysDimsProp>(kDataOpsZeroNew, "12l"));
}

// TermPhysicsProperties (phprop.cpp)
void TermPhysicsProperties(void)
{
    SafeRelease(g_pPhysTypeProp);
    SafeRelease(g_pPhysAttrProp);
    SafeRelease(g_pPhysStateProp);
    SafeRelease(g_pPhysControlProp);
    SafeRelease(g_pPhysDimsProp);
}
