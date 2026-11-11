// Thief PPC: stand-in for the object system (Phase 3, m3.3).
//
// The original loads objects, properties and links as database clients
// (objsys, propman, linkman) and finds an object's property through the
// trait manager: the object's own value, else its donors (traitman.cpp,
// the MetaProp links in priority order: positive priorities above the
// archetype, the archetype link itself at 0, negative below), each donor
// asked the same way. This stand-in reads the tag file blocks the
// renderer needs and resolves them that way:
//
//   L$MetaProp/LD$MetaProp  link id u32, source s32, destination s32,
//                           flavor u16; data: size u32, then id u32 and
//                           the priority s32 (tMetaPropertyPriority)
//   P$<name>                obj s32, size u32, data
//   P$Position              position 3 f32, cell s16, hint s16, bank,
//                           pitch, heading u16 (not inherited)
//   P$ModelName             16 chars        P$Scale       3 f32
//   P$RenderTyp             u32             P$SelfIllum   f32
//   P$ExtraLigh             f32 value, u32 additive (elitprop.h)
//   P$AnimLight             68 bytes (litprop.cpp sAnimLightProp, read
//                           by animlgt.cpp; the lighting compile writes
//                           one per lit object, not inherited)
//   RENDPARAMS (v1.0)       palette name (16 chars), ambient f32
//                           (setup_object_lighting 0x00424D00 reads the
//                           ambient at +0x10)
//
//   L$Contains              as the MetaProp links: the destination is
//                           in the source's inventory, not in the world
//
// The game's archetypes come from dark.gam, the mission's objects and its
// own links from miss<n>.mis. Objects without a model (markers, sounds,
// rooms) and the ones rendered not at all or only in the editor are left
// out.

#include "UnportedObjects.h"

#include <stdlib.h>
#include <string.h>

#include "netprops.h"
#include "playrobj.h"
#include "property.h"
#include "tagfile.h"

struct sPropEntry {
    long obj;
    ulong size;
    const uchar *data;
};

struct sPropTable {
    uchar *block;
    sPropEntry *entries;
    int count;
};

struct sDonor {
    long source, dest, priority;
};

enum { FILE_GAM, FILE_MIS, NUM_FILES };
enum { PROP_POSITION, PROP_MODELNAME, PROP_SCALE, PROP_RENDERTYPE, PROP_SELFILLUM, PROP_EXTRALIGHT, PROP_ANIMLIGHT,
       NUM_PROPS };

static const char *const s_apPropTag[NUM_PROPS] = {
    "P$Position", "P$ModelName", "P$Scale", "P$RenderTyp", "P$SelfIllum", "P$ExtraLigh", "P$AnimLight",
};

static sPropTable s_aTable[NUM_FILES][NUM_PROPS];
static sDonor *s_pDonor;
static int s_nDonors;
static long *s_pContained;
static int s_nContained;
static sStandInObject *s_pObject;
static int s_nObjects;
static float s_fAmbient;

static ulong LE32(const uchar *p)
{
    return (ulong)p[0] | (ulong)p[1] << 8 | (ulong)p[2] << 16 | (ulong)p[3] << 24;
}

static float LEFloat(const uchar *p)
{
    ulong u = LE32(p);
    float f;

    memcpy(&f, &u, 4);
    return f;
}

// A whole block, NULL when missing.
static uchar *ReadBlock(ITagFile *file, const char *name, ulong *size)
{
    TagFileTag tag;
    VersionNum version = { 0x7FFF, 0 };
    uchar *data;

    memset(&tag, 0, sizeof(tag));
    strncpy(tag.label, name, sizeof(tag.label) - 1);
    *size = 0;
    if (file == NULL || file->OpenBlock(&tag, &version) != 0)
        return NULL;
    *size = file->TellFromEnd();
    data = (uchar *)f_malloc(*size ? *size : 1);
    if (data && *size)
        file->Read((char *)data, (int)*size);
    file->CloseBlock();
    return data;
}

static int CompareEntry(const void *a, const void *b)
{
    long x = ((const sPropEntry *)a)->obj, y = ((const sPropEntry *)b)->obj;

    return x < y ? -1 : x > y;
}

static void LoadTable(ITagFile *file, const char *name, sPropTable *t)
{
    ulong size, pos, n = 0;

    t->block = ReadBlock(file, name, &size);
    t->entries = NULL;
    t->count = 0;
    if (t->block == NULL)
        return;
    for (pos = 0; pos + 8 <= size; pos += 8 + LE32(t->block + pos + 4))
        ++n;
    t->entries = (sPropEntry *)f_malloc(sizeof(sPropEntry) * (n ? n : 1));
    for (pos = 0; pos + 8 <= size && t->count < (int)n; pos += 8 + t->entries[t->count++].size) {
        t->entries[t->count].obj = (long)LE32(t->block + pos);
        t->entries[t->count].size = LE32(t->block + pos + 4);
        t->entries[t->count].data = t->block + pos + 8;
        if (pos + 8 + t->entries[t->count].size > size) {
            t->entries[t->count].size = 0;
            break;
        }
    }
    qsort(t->entries, (size_t)t->count, sizeof(sPropEntry), CompareEntry);
}

// The object's own value of a property (the mission's before the game's).
static const sPropEntry *OwnValue(int prop, long obj)
{
    sPropEntry key;
    const sPropEntry *e;
    int f;

    key.obj = obj;
    for (f = NUM_FILES - 1; f >= 0; --f) {
        const sPropTable *t = &s_aTable[f][prop];

        if (t->count && (e = (const sPropEntry *)bsearch(&key, t->entries, (size_t)t->count, sizeof(sPropEntry),
                                                        CompareEntry)) != NULL)
            return e;
    }
    return NULL;
}

static int CompareDonor(const void *a, const void *b)
{
    const sDonor *x = (const sDonor *)a, *y = (const sDonor *)b;

    if (x->source != y->source)
        return x->source < y->source ? -1 : 1;
    // Highest priority first.
    return x->priority > y->priority ? -1 : x->priority < y->priority;
}

static int FirstDonor(long obj)
{
    int lo = 0, hi = s_nDonors;

    while (lo < hi) {
        int mid = (lo + hi) / 2;

        if (s_pDonor[mid].source < obj)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// The trait manager's lookup: own value, else the donors in order.
static const sPropEntry *Inherited(int prop, long obj, int depth)
{
    const sPropEntry *e = OwnValue(prop, obj);
    int i;

    if (e || depth > 16)
        return e;
    for (i = FirstDonor(obj); i < s_nDonors && s_pDonor[i].source == obj; ++i)
        if ((e = Inherited(prop, s_pDonor[i].dest, depth + 1)) != NULL)
            return e;
    return NULL;
}

static int CompareLong(const void *a, const void *b)
{
    long x = *(const long *)a, y = *(const long *)b;

    return x < y ? -1 : x > y;
}

static void LoadLinks(ITagFile *file)
{
    ulong size, dataSize, i, n, dsz, nd;
    uchar *links = ReadBlock(file, "L$MetaProp", &size), *data = ReadBlock(file, "LD$MetaProp", &dataSize);
    long *ids = NULL;
    sDonor *grown;

    if (links == NULL) {
        if (data)
            f_free(data);
        return;
    }
    n = size / 14;
    // The data entries: id and priority pairs, sorted by id to find them.
    dsz = data && dataSize >= 4 ? LE32(data) : 0;
    nd = dsz ? (dataSize - 4) / (4 + dsz) : 0;
    if (nd) {
        ids = (long *)f_malloc(sizeof(long) * 2 * nd);
        for (i = 0; i < nd; ++i) {
            ids[i * 2] = (long)LE32(data + 4 + i * (4 + dsz));
            ids[i * 2 + 1] = dsz >= 4 ? (long)LE32(data + 8 + i * (4 + dsz)) : 0;
        }
        qsort(ids, (size_t)nd, sizeof(long) * 2, CompareLong);
    }
    grown = (sDonor *)f_malloc(sizeof(sDonor) * (s_nDonors + n + 1));
    if (s_pDonor) {
        memcpy(grown, s_pDonor, sizeof(sDonor) * s_nDonors);
        f_free(s_pDonor);
    }
    s_pDonor = grown;
    for (i = 0; i < n; ++i) {
        long id = (long)LE32(links + i * 14);
        const long *found = ids ? (const long *)bsearch(&id, ids, (size_t)nd, sizeof(long) * 2, CompareLong) : NULL;
        sDonor *d = &s_pDonor[s_nDonors++];

        d->source = (long)LE32(links + i * 14 + 4);
        d->dest = (long)LE32(links + i * 14 + 8);
        d->priority = found ? found[1] : 0;
    }
    if (ids)
        f_free(ids);
    f_free(links);
    if (data)
        f_free(data);
}

// L$Contains (same layout as the MetaProp links): the destination is in
// the source's inventory (the player's compass, the archer's bow) and is
// not in the world.
static void LoadContained(ITagFile *file)
{
    ulong size, i, n;
    uchar *links = ReadBlock(file, "L$Contains", &size);
    long *grown;

    if (links == NULL)
        return;
    n = size / 14;
    grown = (long *)f_malloc(sizeof(long) * (s_nContained + n + 1));
    if (s_pContained) {
        memcpy(grown, s_pContained, sizeof(long) * s_nContained);
        f_free(s_pContained);
    }
    s_pContained = grown;
    for (i = 0; i < n; ++i)
        s_pContained[s_nContained++] = (long)LE32(links + i * 14 + 8);
    f_free(links);
}

void StandInFreeObjects(void)
{
    int f, p;

    for (f = 0; f < NUM_FILES; ++f)
        for (p = 0; p < NUM_PROPS; ++p) {
            if (s_aTable[f][p].block)
                f_free(s_aTable[f][p].block);
            if (s_aTable[f][p].entries)
                f_free(s_aTable[f][p].entries);
            memset(&s_aTable[f][p], 0, sizeof(sPropTable));
        }
    if (s_pDonor)
        f_free(s_pDonor);
    s_pDonor = NULL;
    s_nDonors = 0;
    if (s_pContained)
        f_free(s_pContained);
    s_pContained = NULL;
    s_nContained = 0;
    if (s_pObject)
        f_free(s_pObject);
    s_pObject = NULL;
    s_nObjects = 0;
    s_fAmbient = 0;
}

int StandInLoadObjects(ITagFile *gam, ITagFile *mis)
{
    ITagFile *files[NUM_FILES] = { gam, mis };
    const sPropTable *pos;
    ulong size;
    uchar *params;
    int f, p, i, unlit = 0;

    StandInFreeObjects();
    for (f = 0; f < NUM_FILES; ++f) {
        for (p = 0; p < NUM_PROPS; ++p)
            LoadTable(files[f], s_apPropTag[p], &s_aTable[f][p]);
        LoadLinks(files[f]);
        LoadContained(files[f]);
    }
    qsort(s_pDonor, (size_t)s_nDonors, sizeof(sDonor), CompareDonor);
    if (s_nContained)
        qsort(s_pContained, (size_t)s_nContained, sizeof(long), CompareLong);
    if ((params = ReadBlock(mis, "RENDPARAMS", &size)) != NULL) {
        if (size >= 20)
            s_fAmbient = LEFloat(params + 16);
        f_free(params);
    }
    pos = &s_aTable[FILE_MIS][PROP_POSITION];
    if (pos->count == 0)
        return FALSE;
    s_pObject = (sStandInObject *)f_malloc(sizeof(sStandInObject) * pos->count);
    for (i = 0; i < pos->count; ++i) {
        const sPropEntry *e = &pos->entries[i], *v;
        sStandInObject *o = &s_pObject[s_nObjects];

        if (e->obj <= 0 || e->size < 22)
            continue;
        if (s_nContained && bsearch(&e->obj, s_pContained, (size_t)s_nContained, sizeof(long), CompareLong))
            continue;
        memset(o, 0, sizeof(*o));
        o->obj = e->obj;
        o->pos.x = LEFloat(e->data);
        o->pos.y = LEFloat(e->data + 4);
        o->pos.z = LEFloat(e->data + 8);
        o->bank = (ushort)(e->data[16] | e->data[17] << 8);
        o->pitch = (ushort)(e->data[18] | e->data[19] << 8);
        o->heading = (ushort)(e->data[20] | e->data[21] << 8);
        if ((v = Inherited(PROP_MODELNAME, o->obj, 0)) == NULL || v->size == 0 || v->data[0] == 0)
            continue;
        memcpy(o->model, v->data, v->size < 15 ? v->size : 15);
        o->renderType = (v = Inherited(PROP_RENDERTYPE, o->obj, 0)) != NULL && v->size >= 4 ? (int)LE32(v->data)
                                                                                            : kRenderNormally;
        if (o->renderType == kRenderNotAtAll || o->renderType == kRenderEditorOnly)
            continue;
        unlit += o->renderType == kRenderUnlit;
        o->scale.x = o->scale.y = o->scale.z = 1.0f;
        if ((v = Inherited(PROP_SCALE, o->obj, 0)) != NULL && v->size >= 12) {
            o->scale.x = LEFloat(v->data);
            o->scale.y = LEFloat(v->data + 4);
            o->scale.z = LEFloat(v->data + 8);
        }
        o->selfIllum = (v = Inherited(PROP_SELFILLUM, o->obj, 0)) != NULL && v->size >= 4 ? LEFloat(v->data) : 1.0f;
        if ((v = Inherited(PROP_EXTRALIGHT, o->obj, 0)) != NULL && v->size >= 8) {
            o->hasExtraLight = TRUE;
            o->extraLight = LEFloat(v->data);
            o->extraAdditive = LE32(v->data + 4) != 0;
        }
        ++s_nObjects;
    }
    ThiefLogAlways("objects: %d of %d positioned objects have a model (%d unlit, %d contained left out), %d MetaProp "
                   "links, ambient %.3f", s_nObjects, pos->count, unlit, s_nContained, s_nDonors, s_fAmbient);
    return TRUE;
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
    return s_aTable[FILE_MIS][PROP_ANIMLIGHT].count;
}

const uchar *StandInAnimLight(int i, long *obj, ulong *size)
{
    const sPropTable *t = &s_aTable[FILE_MIS][PROP_ANIMLIGHT];

    if (i < 0 || i >= t->count)
        return NULL;
    *obj = t->entries[i].obj;
    *size = t->entries[i].size;
    return t->entries[i].data;
}

float StandInMissionAmbient(void)
{
    return s_fAmbient;
}

// Stand-ins for what the reconstructed object system (objsys.cpp) links
// against until critical-path steps 1.4 (propface.cpp: CreateBoolProperty)
// and 1.9 (playrobj.cpp, netprops.cpp) bring the originals. Nothing
// creates the object system before 1.9.
IBoolProperty *CreateBoolProperty(const sPropertyDesc *, ePropertyImpl)
{
    return NULL;
}

int ObjNetworkCategory(ObjID)
{
    return kObjNetworkNone;
}

ObjID gPlayerObj;
