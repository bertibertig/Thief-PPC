// Thief PPC: src\physics\phprop.cpp (Dromed.exe module phprop.obj), the
// physics' properties: here "PhysType" (cPhysTypeProp: the model's type,
// its number of submodels, remove-on-sleep), whose load notification
// reads the mission's PHYS_SYSTEM block (the objects' models,
// physapi.cpp PhysRead).
//
// Left out: PhysAttr, PhysState, PhysControl, PhysDims (still the
// stand-ins of UnportedProps.cpp: their values only matter once the
// models are made from the properties, critical path step 4.3), the
// listeners that make or change models when a value changes, and the
// save (PhysWrite).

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

// Dromed.exe 0x005219B0 (InitPhysicsProperties): PhysType; the others
// are left out (see the top).
void InitPhysicsProperties(void)
{
    IDataOps *ops = new cPhysTypeOps;
    IPropertyStore *store = CreateGenericPropertyStore(kPropertyImplLlist, ops);

    g_pPhysTypeProp = new cPhysTypeProperty(&kPhysTypeDesc, store);
    ops->Release();
    SafeRelease(store);
}

// TermPhysicsProperties (phprop.cpp)
void TermPhysicsProperties(void)
{
    SafeRelease(g_pPhysTypeProp);
}
