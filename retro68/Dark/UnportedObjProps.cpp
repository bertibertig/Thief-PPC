// Thief PPC: stand-in accessors of the object properties the renderer
// reads (UnportedObjProps.h).
//
// The properties come from the property system (dbLoad through the
// object system's loop client); the stand-in registration of
// UnportedProps.cpp makes them as their modules do; the positions are
// objpos.cpp's (ObjPosGet):
//
//   ModelName   16 chars        Scale       3 f32 (not inherited)
//   RenderType  int             SelfIllum   float (1 when not set)
//   ExtraLight  f32 value, u32 additive (not inherited, flags 0x11)
//   AnimLight   68 bytes (not inherited)
//   Contains    the destination is in the source's inventory, not in
//               the world
//
// The values are in native order (the ops' layouts swap them on load).
// RENDPARAMS is a mission block of its own, read here until missrend.
// The renderer's list is built once after the load, in ascending object
// order (the order of the mission's P$Position block); an object that
// moves afterwards (a door: doorphys.cpp) reaches it through a position
// listener (ObjPosListen, once a frame from ObjPosSynchronize), which
// updates the entry and has the renderer pose the object again
// (rendobj_object_moved).

#include "UnportedObjProps.h"

#include <string.h>

#include "appagg.h"
#include "iobjsys.h"
#include "linkman.h"
#include "lnkquery.h"
#include "netprops.h"
#include "objpos.h"
#include "portal.h"
#include "playrobj.h"
#include "propface.h"
#include "propman.h"
#include "relation.h"
#include "tagfile.h"
#include "UnportedProps.h"

struct sAnimLightEntry {
    long obj;
    const uchar *data;
};

static sStandInObject *s_pObject;
static int s_nObjects;
static sAnimLightEntry *s_pAnimLight;
static int s_nAnimLights;
static float s_fAmbient;

static IUnportedBlockProperty *BlockProperty(IPropertyManager *propMan, const char *name)
{
    IProperty *prop = propMan->GetPropertyNamed(name);
    IUnportedBlockProperty *block = NULL;

    if (prop != NULL) {
        prop->QueryInterface(&IID_IUnportedBlockProperty, (void **)&block);
        prop->Release();
    }
    return block;
}

static void *TypedProperty(IPropertyManager *propMan, const char *name, REFIID id)
{
    IProperty *prop = propMan->GetPropertyNamed(name);
    void *typed = NULL;

    if (prop != NULL) {
        prop->QueryInterface(id, &typed);
        prop->Release();
    }
    return typed;
}

static float NativeFloat(const uchar *p)
{
    float f;

    memcpy(&f, p, 4);
    return f;
}

static ulong Native32(const uchar *p)
{
    ulong u;

    memcpy(&u, p, 4);
    return u;
}

static void ReadRendParams(ITagFile *mis)
{
    static const TagFileTag tag = { "RENDPARAMS" };
    VersionNum version = { 0x7FFF, 0 };
    char palette[16];

    s_fAmbient = 0;
    if (mis == NULL || mis->OpenBlock(&tag, &version) != 0)
        return;
    if (mis->TellFromEnd() >= 20 && mis->Read(palette, 16) == 16)
        s_fAmbient = TagFileReadFloat(mis);
    mis->CloseBlock();
}

// The position listener: the entry of a drawn object follows it.
static void StandInObjectMoved(ObjID obj, const Position *pos, void *)
{
    int lo = 0, hi = s_nObjects - 1;

    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        sStandInObject *o = &s_pObject[mid];

        if (o->obj < obj) {
            lo = mid + 1;
        } else if (o->obj > obj) {
            hi = mid - 1;
        } else {
            if (o->pos.x == pos->loc.vec.x && o->pos.y == pos->loc.vec.y && o->pos.z == pos->loc.vec.z
                && o->bank == pos->fac.tx && o->pitch == pos->fac.ty && o->heading == pos->fac.tz)
                return;
            o->pos = pos->loc.vec;
            o->bank = pos->fac.tx;
            o->pitch = pos->fac.ty;
            o->heading = pos->fac.tz;
            rendobj_object_moved(obj);
            return;
        }
    }
}

void StandInFreeObjects(void)
{
    if (s_pObject)
        f_free(s_pObject);
    s_pObject = NULL;
    s_nObjects = 0;
    if (s_pAnimLight)
        f_free(s_pAnimLight);
    s_pAnimLight = NULL;
    s_nAnimLights = 0;
    s_fAmbient = 0;
}

int StandInBuildObjects(ITagFile *mis)
{
    IObjectSystem *objSys = AppGetObj(IObjectSystem);
    IPropertyManager *propMan = AppGetObj(IPropertyManager);
    ILinkManager *linkMan = AppGetObj(ILinkManager);
    IUnportedBlockProperty *model = BlockProperty(propMan, "ModelName");
    IUnportedBlockProperty *scale = BlockProperty(propMan, "Scale");
    IUnportedBlockProperty *extra = BlockProperty(propMan, "ExtraLight");
    IUnportedBlockProperty *animLight = BlockProperty(propMan, "AnimLight");
    IIntProperty *renderType = (IIntProperty *)TypedProperty(propMan, "RenderType", &IID_IIntProperty);
    IFloatProperty *selfIllum = (IFloatProperty *)TypedProperty(propMan, "SelfIllum", &IID_IFloatProperty);
    IRelation *contains = linkMan->GetRelationNamed("Contains");
    ObjID obj, max = objSys->MaxObjID();
    int positioned = 0, unlit = 0, contained = 0, n = 0;

    static int s_bListening;

    StandInFreeObjects();
    if (!s_bListening) {
        s_bListening = TRUE;
        ObjPosListen(StandInObjectMoved, NULL);
    }
    ReadRendParams(mis);
    if (model == NULL || scale == NULL || extra == NULL || animLight == NULL || renderType == NULL
        || selfIllum == NULL) {
        ThiefLogAlways("objects: renderer properties missing");
        max = 0;
    }
    for (obj = 1; obj < max; ++obj)
        n += objSys->Exists(obj) != 0;
    s_pObject = (sStandInObject *)f_malloc(sizeof(sStandInObject) * (n > 0 ? n : 1));
    s_pAnimLight = (sAnimLightEntry *)f_malloc(sizeof(sAnimLightEntry) * (n > 0 ? n : 1));
    for (obj = 1; obj < max; ++obj) {
        sStandInObject *o = &s_pObject[s_nObjects];
        uchar *name = NULL, *v = NULL;
        Position *p;
        int type = kRenderNormally;
        float illum = 1.0f;

        if (!objSys->Exists(obj))
            continue;
        if (animLight->IsSimplyRelevant(obj) && animLight->GetSimple(obj, (void **)&v) && v != NULL) {
            s_pAnimLight[s_nAnimLights].obj = obj;
            s_pAnimLight[s_nAnimLights++].data = v;
        }
        if ((p = ObjPosGet(obj)) == NULL)
            continue;
        ++positioned;
        if (contains != NULL && contains->AnyLinks(LINKOBJ_WILDCARD, obj)) {
            ++contained;
            continue;
        }
        if (!model->Get(obj, (void **)&name) || name == NULL || name[0] == 0)
            continue;
        renderType->Get(obj, &type);
        if (type == kRenderNotAtAll || type == kRenderEditorOnly)
            continue;
        memset(o, 0, sizeof(*o));
        o->obj = obj;
        o->pos = p->loc.vec;
        o->bank = p->fac.tx;
        o->pitch = p->fac.ty;
        o->heading = p->fac.tz;
        memcpy(o->model, name, 15);
        o->renderType = type;
        unlit += type == kRenderUnlit;
        o->scale.x = o->scale.y = o->scale.z = 1.0f;
        if (scale->Get(obj, (void **)&v) && v != NULL) {
            o->scale.x = NativeFloat(v);
            o->scale.y = NativeFloat(v + 4);
            o->scale.z = NativeFloat(v + 8);
        }
        selfIllum->Get(obj, &illum);
        o->selfIllum = illum;
        if (extra->Get(obj, (void **)&v) && v != NULL) {
            o->hasExtraLight = TRUE;
            o->extraLight = NativeFloat(v);
            o->extraAdditive = Native32(v + 4) != 0;
        }
        ++s_nObjects;
    }
    ThiefLogAlways("objects: %d of %d positioned objects have a model (%d unlit, %d contained left out), "
                   "%d animated lights, ambient %.3f", s_nObjects, positioned, unlit, contained, s_nAnimLights,
                   s_fAmbient);
    SafeRelease(contains);
    SafeRelease(model);
    SafeRelease(scale);
    SafeRelease(extra);
    SafeRelease(animLight);
    SafeRelease(renderType);
    SafeRelease(selfIllum);
    linkMan->Release();
    propMan->Release();
    objSys->Release();
    return s_nObjects > 0;
}

int StandInObjectCount(void)
{
    return s_nObjects;
}

const sStandInObject *StandInObject(int i)
{
    return i >= 0 && i < s_nObjects ? &s_pObject[i] : NULL;
}

int StandInAnimLightCount(void)
{
    return s_nAnimLights;
}

const uchar *StandInAnimLight(int i, long *obj, ulong *size)
{
    if (i < 0 || i >= s_nAnimLights)
        return NULL;
    *obj = s_pAnimLight[i].obj;
    *size = 68;
    return s_pAnimLight[i].data;
}

float StandInMissionAmbient(void)
{
    return s_fAmbient;
}

int StandInPlayerStart(long *obj, mxs_vector *pos, ushort *bank, ushort *pitch, ushort *heading)
{
    ILinkManager *linkMan = AppGetObj(ILinkManager);
    IRelation *factory = linkMan->GetRelationNamed("PlayerFactory");
    ILinkQuery *query;
    sLink link;
    Position *p;
    int found = FALSE;

    if (factory != NULL) {
        query = factory->Query(LINKOBJ_WILDCARD, LINKOBJ_WILDCARD);
        if (!query->Done()) {
            query->Link(&link);
            if ((p = ObjPosGet(link.source)) != NULL) {
                *obj = link.source;
                *pos = p->loc.vec;
                *bank = p->fac.tx;
                *pitch = p->fac.ty;
                *heading = p->fac.tz;
                found = TRUE;
            }
        }
        query->Release();
    }
    SafeRelease(factory);
    linkMan->Release();
    return found;
}

// Stand-ins for what the reconstructed object system (objsys.cpp) links
// against until netprops.cpp comes.
int ObjNetworkCategory(ObjID)
{
    return kObjNetworkNone;
}

