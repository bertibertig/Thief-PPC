// Thief PPC: the object models (see objmodel.h).
//
// objmodelLoadModel (objmodel.c, Dromed.exe 0x004268A0) loads <name>.bin
// through the resource manager from the obj\ path, and
// objmodelSetupMdTextures (0x00426EC0) puts each texture material's
// bitmap into the md library's texture table at the material's slot
// (mdd_vtext_tab[mat.num]); md_mat_colors_set (0x00617950) puts each
// colour material's palette index at its slot (mdd_vcolor_tab[mat.num] =
// grd_ipal[mat.ipal]). The resource manager is not reconstructed: models
// and textures are read from obj.crf with the zip storage, textures from
// txt16\ first, then txt\ (the 16-bit versions of a few). A texture whose
// palette is not the game palette is remapped into it, as the 8-bit game
// does; the mip levels are texmem's.
//
// The file (mds.h, little-endian, packed): a 110-byte header (version 3)
// or 122 bytes (version 4: material flags, auxiliary materials), then
// subobjects (93 bytes), materials (26), uvs (8), vhots (16), points
// (12), lights (8: material u16, point u16, normal packed 10:10:10),
// normals (12), polygons (12 + 2 * num * (2 or 3) bytes, version 4 one
// more: the material) and nodes, all at the header's offsets.
//
// A mesh (mms.h, "LGMM"; objmodelLoadModel loads both kinds by the
// header) is a 68-byte header (counts, then the offsets of the
// segment/material map, segments, materials, single-material segments,
// polygons, polygon normals, vertices, vertex uv and normals, weights),
// segments (20 bytes: bbox, joint, flags, data chunk), materials (40 bytes
// in version 1, 56 with alpha and self-illumination in version 2),
// single-material segments (16: data chunk, material, segment), triangles
// (16), normals and vertices (12), uvn (12: u, v, packed normal) and
// weights (4). Meshes and their textures come from mesh.crf.

#include "objmodel.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "gif.h"
#include "storezip.h"
#include "texmem.h"

class cModelMem : public IResMemOverride {
public:
    long QueryInterface(const void *, void **object) { *object = this; return 0; }
    ulong AddRef() { return 1; }
    ulong Release() { return 1; }
    void *Alloc(ulong size) { return f_malloc(size); }
    void Free(void *block) { f_free(block); }
};

static cModelMem s_Mem;

#define MAX_MODELS 256

struct sModelSlot {
    char name[16];
    sMdModel *model;            // NULL: tried, missing
};

struct sMeshSlot {
    char name[16];
    sMmModel *mesh;             // NULL: tried, missing
};

static sModelSlot s_aModel[MAX_MODELS];
static int s_nModels;
static sMeshSlot s_aMesh[MAX_MODELS];
static int s_nMeshes;
static cZipStorage *s_pObj, *s_pMesh;
static int s_nSlot = -1;

static ulong LE32(const uchar *p)
{
    return (ulong)p[0] | (ulong)p[1] << 8 | (ulong)p[2] << 16 | (ulong)p[3] << 24;
}

static ushort LE16(const uchar *p)
{
    return (ushort)(p[0] | p[1] << 8);
}

static float LEFloat(const uchar *p)
{
    ulong u = LE32(p);
    float f;

    memcpy(&f, &u, 4);
    return f;
}

// X_NORM, Y_NORM, Z_NORM: 10 bits each, 1:1:8 fixed point.
static void UnpackNormal(ulong norm, mxs_vector *v)
{
    v->x = (short)((norm >> 16) & 0xFFC0) / 16384.0f;
    v->y = (short)((norm >> 6) & 0xFFC0) / 16384.0f;
    v->z = (short)((norm << 4) & 0xFFC0) / 16384.0f;
}

static void LEVector(const uchar *p, mxs_vector *v)
{
    v->x = LEFloat(p);
    v->y = LEFloat(p + 4);
    v->z = LEFloat(p + 8);
}

int ObjModelInit(cZipStorage *obj, cZipStorage *mesh)
{
    ObjModelFreeAll();
    s_pObj = obj;
    s_pMesh = mesh;
    s_nSlot = TexmemGameSlot();
    return obj != NULL && s_nSlot >= 0;
}

uchar ObjModelColour(ulong ipal)
{
    const uchar *inverse = TexmemSlotInverse(s_nSlot);

    return inverse ? inverse[ipal & 0x7FFF] : 0;
}

static IStoreStream *OpenStream(cZipStorage *zip, const char *folder, const char *name)
{
    IStore *store;
    IStoreStream *stream;

    if (zip == NULL)
        return NULL;
    if (folder == NULL)
        return zip->OpenStream(name, 0);
    store = zip->GetSubstorage(folder, 0);
    if (store == NULL)
        return NULL;
    stream = store->OpenStream(name, 0);
    store->Release();
    return stream;
}

// A texture by its material name (with extension), in the game palette.
static grs_bitmap *LoadTexture(cZipStorage *zip, const char *name)
{
    static const char *const folders[2] = { "txt16", "txt" };
    IStoreStream *stream = NULL;
    grs_bitmap *bm, *mips;
    uchar colours[768];
    int i;

    for (i = 0; i < 2 && stream == NULL; ++i)
        stream = OpenStream(zip, folders[i], name);
    if (stream == NULL)
        return NULL;
    bm = ResGifReadImage(stream, &s_Mem, colours);
    stream->Close();
    stream->Release();
    if (bm == NULL)
        return NULL;
    {
        const uchar *game = TexmemSlotPalette(s_nSlot), *inverse = TexmemSlotInverse(s_nSlot);

        if (game && inverse && memcmp(colours, game, 768) != 0) {
            uchar remap[256];
            long n = (long)bm->w * bm->h;

            for (i = 0; i < 256; ++i)
                remap[i] = i == 0 ? 0
                                  : inverse[(colours[i * 3] >> 3) << 10 | (colours[i * 3 + 1] >> 3) << 5 |
                                            colours[i * 3 + 2] >> 3];
            for (i = 0; i < n; ++i)
                bm->bits[i] = remap[bm->bits[i]];
        }
    }
    mips = TexmemMakeMips(bm, s_nSlot);
    if (mips == NULL)
        ThiefLogAlways("objmodel: texture %s is %dx%d, not a power of two", name, bm->w, bm->h);
    s_Mem.Free(bm);
    return mips;
}

static void FreeModel(sMdModel *m)
{
    int i;

    if (m == NULL)
        return;
    for (i = 0; i < m->numMats; ++i)
        if (m->mats[i].texture)
            f_free(m->mats[i].texture);
    f_free(m->subobjs);
    f_free(m->mats);
    f_free(m->points);
    f_free(m->lights);
    f_free(m->norms);
    f_free(m->uvs);
    f_free(m->pgons);
    f_free(m->pgonVerts);
    f_free(m->nodes);
    f_free(m->pgonAt);
    f_free(m);
}

static void FreeMesh(sMmModel *m)
{
    int i;

    if (m == NULL)
        return;
    for (i = 0; i < m->numMats; ++i)
        if (m->mats[i].texture)
            f_free(m->mats[i].texture);
    f_free(m->segs);
    f_free(m->mats);
    f_free(m->smatsegs);
    f_free(m->pgons);
    f_free(m->norms);
    f_free(m->verts);
    f_free(m->uvns);
    f_free(m->weights);
    f_free(m);
}

void ObjModelFreeAll(void)
{
    int i;

    for (i = 0; i < s_nModels; ++i)
        FreeModel(s_aModel[i].model);
    s_nModels = 0;
    for (i = 0; i < s_nMeshes; ++i)
        FreeMesh(s_aMesh[i].mesh);
    s_nMeshes = 0;
}

static void *Alloc0(size_t size)
{
    void *p = f_malloc(size ? size : 1);

    if (p)
        memset(p, 0, size ? size : 1);
    return p;
}

// The nodes as render_node_b2f reads them (they stay little-endian and
// are read through ObjModelNodeU16/Float): raw (type, sphere 16, num u16,
// polys), split (type, sphere, before u16, norm u16, d f32, behind u16,
// front u16, after u16, polys), call (type, sphere, before u16, node u16,
// after u16, polys), vcall (type, sphere, index u16), subobj (type,
// index u16). FALSE when one runs past the end.
static int CheckNodes(const uchar *n, ulong size)
{
    ulong pos = 0, need;

    while (pos < size) {
        switch (n[pos]) {
        case MD_NODE_RAW:
            need = pos + 0x13 > size ? 0 : 0x13 + LE16(n + pos + 0x11) * 2;
            break;
        case MD_NODE_SPLIT:
            need = pos + 0x1F > size ? 0 : 0x1F + (LE16(n + pos + 0x11) + LE16(n + pos + 0x1D)) * 2;
            break;
        case MD_NODE_CALL:
            need = pos + 0x17 > size ? 0 : 0x17 + (LE16(n + pos + 0x11) + LE16(n + pos + 0x15)) * 2;
            break;
        case MD_NODE_VCALL:
            need = 0x13;
            break;
        case MD_NODE_SUBOBJ:
            need = 3;
            break;
        default:
            need = 0;
            break;
        }
        if (need == 0 || pos + need > size)
            return FALSE;
        pos += need;
    }
    return TRUE;
}

static sMdModel *Parse(const uchar *d, ulong size)
{
    sMdModel *m;
    ulong subOff, matOff, uvOff, vhotOff, pointOff, lightOff, normOff, pgonOff, nodeOff, modSize, amatOff = 0,
          amatSize = 0, pos, verts = 0;
    int i, k, header;

    if (size < 110 || memcmp(d, "LGMD", 4) != 0)
        return NULL;
    m = (sMdModel *)Alloc0(sizeof(sMdModel));
    m->version = LE32(d + 4);
    if (m->version != 3 && m->version != 4) {
        f_free(m);
        return NULL;
    }
    header = m->version == 4 ? 122 : 110;
    memcpy(m->name, d + 8, 8);
    m->radius = LEFloat(d + 16);
    LEVector(d + 24, &m->bmax);
    LEVector(d + 36, &m->bmin);
    m->numPgons = LE16(d + 60);
    m->numPoints = LE16(d + 62);
    m->numMats = d[66];
    m->numSubobjs = d[69];
    subOff = LE32(d + 70);
    matOff = LE32(d + 74);
    uvOff = LE32(d + 78);
    vhotOff = LE32(d + 82);
    pointOff = LE32(d + 86);
    lightOff = LE32(d + 90);
    normOff = LE32(d + 94);
    pgonOff = LE32(d + 98);
    nodeOff = LE32(d + 102);
    modSize = LE32(d + 106);
    if (m->version == 4 && size >= 122) {
        amatOff = LE32(d + 114);
        amatSize = LE32(d + 118);
    }
    if (modSize > size || subOff < (ulong)header || matOff < subOff || uvOff < matOff || pointOff + 12 * m->numPoints > lightOff ||
        lightOff > normOff || normOff > pgonOff || pgonOff > nodeOff || nodeOff > modSize ||
        subOff + 93 * m->numSubobjs > matOff || matOff + 26 * m->numMats > uvOff || uvOff > vhotOff) {
        f_free(m);
        return NULL;
    }
    m->numUvs = (int)((vhotOff - uvOff) / 8);
    m->numLights = (int)((normOff - lightOff) / 8);
    m->numNorms = (int)((pgonOff - normOff) / 12);
    m->subobjs = (sMdSubobj *)Alloc0(sizeof(sMdSubobj) * m->numSubobjs);
    for (i = 0; i < m->numSubobjs; ++i) {
        const uchar *s = d + subOff + i * 93;
        sMdSubobj *so = &m->subobjs[i];

        so->type = s[8];
        so->parm = (long)LE32(s + 9);
        for (k = 0; k < 9; ++k)
            so->mat[k] = LEFloat(s + 21 + k * 4);
        LEVector(s + 57, &so->vec);
        so->child = (short)LE16(s + 69);
        so->next = (short)LE16(s + 71);
        so->point_start = LE16(s + 77);
        so->point_num = LE16(s + 79);
        so->light_start = LE16(s + 81);
        so->light_num = LE16(s + 83);
        so->norm_start = LE16(s + 85);
        so->norm_num = LE16(s + 87);
    }
    memset(m->slotMat, -1, sizeof(m->slotMat));
    m->mats = (sMdMat *)Alloc0(sizeof(sMdMat) * m->numMats);
    for (i = 0; i < m->numMats; ++i) {
        const uchar *s = d + matOff + i * 26;
        sMdMat *mat = &m->mats[i];
        char name[17];

        memcpy(name, s, 16);
        name[16] = 0;
        mat->type = s[16];
        mat->num = s[17];
        mat->ipal = LE32(s + 22);
        if (amatOff && amatSize >= 8 && amatOff + amatSize * (i + 1) <= size) {
            mat->trans = LEFloat(d + amatOff + amatSize * i);
            mat->illum = LEFloat(d + amatOff + amatSize * i + 4);
        }
        if (mat->type == 0)
            mat->texture = LoadTexture(s_pObj, name);
        if (mat->type == 0 && mat->texture == NULL)
            ThiefLogAlways("objmodel: %s: texture %s missing", m->name, name);
        m->slotMat[mat->num] = (signed char)i;
    }
    m->uvs = (float *)Alloc0(sizeof(float) * 2 * m->numUvs);
    for (i = 0; i < m->numUvs * 2; ++i)
        m->uvs[i] = LEFloat(d + uvOff + i * 4);
    m->points = (mxs_vector *)Alloc0(sizeof(mxs_vector) * m->numPoints);
    for (i = 0; i < m->numPoints; ++i)
        LEVector(d + pointOff + i * 12, &m->points[i]);
    m->lights = (sMdLight *)Alloc0(sizeof(sMdLight) * m->numLights);
    for (i = 0; i < m->numLights; ++i) {
        const uchar *s = d + lightOff + i * 8;
        ulong norm = LE32(s + 4);

        m->lights[i].mat = LE16(s);
        m->lights[i].point = LE16(s + 2);
        UnpackNormal(norm, &m->lights[i].norm);
    }
    m->norms = (mxs_vector *)Alloc0(sizeof(mxs_vector) * m->numNorms);
    for (i = 0; i < m->numNorms; ++i)
        LEVector(d + normOff + i * 12, &m->norms[i]);
    // Polygons: count the vertex index words first.
    m->pgonBytes = nodeOff - pgonOff;
    for (pos = pgonOff, i = 0; i < m->numPgons; ++i) {
        int num = d[pos + 5], words = num * ((d[pos + 4] & MD_PGON_PRIM_MASK) == MD_PGON_PRIM_TMAP ? 3 : 2);

        verts += words;
        pos += 12 + words * 2 + (m->version == 4);
        if (pos > nodeOff)
            break;
    }
    if (i < m->numPgons) {
        ThiefLogAlways("objmodel: %s: polygon list broken", m->name);
        FreeModel(m);
        return NULL;
    }
    m->pgons = (sMdPgon *)Alloc0(sizeof(sMdPgon) * m->numPgons);
    m->pgonVerts = (ushort *)Alloc0(sizeof(ushort) * verts);
    m->pgonAt = (short *)f_malloc(sizeof(short) * (m->pgonBytes + 1));
    for (pos = 0; pos <= m->pgonBytes; ++pos)
        m->pgonAt[pos] = -1;
    for (pos = pgonOff, verts = 0, i = 0; i < m->numPgons; ++i) {
        sMdPgon *p = &m->pgons[i];
        int words;

        m->pgonAt[pos - pgonOff] = (short)i;
        p->data = LE16(d + pos + 2);
        p->type = d[pos + 4];
        p->num = d[pos + 5];
        p->norm = LE16(d + pos + 6);
        p->d = LEFloat(d + pos + 8);
        words = p->num * ((p->type & MD_PGON_PRIM_MASK) == MD_PGON_PRIM_TMAP ? 3 : 2);
        p->verts = m->pgonVerts + verts;
        for (k = 0; k < words; ++k)
            m->pgonVerts[verts + k] = LE16(d + pos + 12 + k * 2);
        verts += words;
        pos += 12 + words * 2;
        p->mat = 0xFF;
        if (m->version == 4)
            p->mat = d[pos++];
    }
    m->nodeSize = modSize - nodeOff;
    m->nodes = (uchar *)f_malloc(m->nodeSize ? m->nodeSize : 1);
    memcpy(m->nodes, d + nodeOff, m->nodeSize);
    if (!CheckNodes(m->nodes, m->nodeSize)) {
        ThiefLogAlways("objmodel: %s: node list broken", m->name);
        FreeModel(m);
        return NULL;
    }
    return m;
}

ushort ObjModelNodeU16(const sMdModel *m, ulong offset)
{
    return LE16(m->nodes + offset);
}

float ObjModelNodeFloat(const sMdModel *m, ulong offset)
{
    return LEFloat(m->nodes + offset);
}

sMdModel *ObjModelGet(const char *name)
{
    char file[32];
    IStoreStream *stream;
    uchar *data;
    long size;
    sModelSlot *slot;
    int i;

    for (i = 0; i < s_nModels; ++i)
        if (strcasecmp(s_aModel[i].name, name) == 0)
            return s_aModel[i].model;
    if (s_nModels == MAX_MODELS)
        return NULL;
    slot = &s_aModel[s_nModels++];
    strncpy(slot->name, name, sizeof(slot->name) - 1);
    slot->name[sizeof(slot->name) - 1] = 0;
    slot->model = NULL;
    sprintf(file, "%.15s.bin", name);
    if ((stream = OpenStream(s_pObj, NULL, file)) == NULL) {
        return NULL;
    }
    size = stream->GetSize();
    data = (uchar *)f_malloc((size_t)(size > 0 ? size : 1));
    if (data && size > 0 && stream->Read(size, (char *)data) == size)
        slot->model = Parse(data, (ulong)size);
    stream->Close();
    stream->Release();
    if (data)
        f_free(data);
    if (slot->model == NULL)
        ThiefLogAlways("objmodel: %s is broken", file);
    return slot->model;
}

// A mesh file (see the top of the file); NULL when an offset or index
// runs past the data.
static sMmModel *ParseMesh(const uchar *d, ulong size)
{
    sMmModel *m;
    ulong segOff, matOff, smatsegOff, pgonOff, normOff, vertOff, uvnOff, weightOff, matSize;
    int i, k, norms;

    if (size < 68 || memcmp(d, "LGMM", 4) != 0)
        return NULL;
    m = (sMmModel *)Alloc0(sizeof(sMmModel));
    m->version = LE32(d + 4);
    m->radius = LEFloat(d + 8);
    m->numSegs = d[21];
    m->numMats = d[22];
    m->numSmatsegs = d[23];
    m->numPgons = LE16(d + 24);
    m->numVerts = LE16(d + 26);
    m->numWeights = LE16(d + 28);
    segOff = LE32(d + 36);
    matOff = LE32(d + 40);
    smatsegOff = LE32(d + 44);
    pgonOff = LE32(d + 48);
    normOff = LE32(d + 52);
    vertOff = LE32(d + 56);
    uvnOff = LE32(d + 60);
    weightOff = LE32(d + 64);
    matSize = m->version >= 2 ? 56 : 40;
    // The polygon normals fill the gap up to the vertices.
    norms = vertOff > normOff ? (int)((vertOff - normOff) / 12) : 0;
    if (m->version < 1 || m->version > 2 || segOff + 20 * m->numSegs > size || matOff + matSize * m->numMats > size ||
        smatsegOff + 16 * m->numSmatsegs > size || pgonOff + 16 * m->numPgons > size ||
        normOff + 12 * norms > size || vertOff + 12 * m->numVerts > size || uvnOff + 12 * m->numVerts > size ||
        weightOff + 4 * m->numWeights > size) {
        FreeMesh(m);
        return NULL;
    }
    m->segs = (sMmSeg *)Alloc0(sizeof(sMmSeg) * m->numSegs);
    for (i = 0; i < m->numSegs; ++i) {
        m->segs[i].joint = d[segOff + i * 20 + 4];
        m->segs[i].flags = d[segOff + i * 20 + 7];
    }
    m->mats = (sMmMat *)Alloc0(sizeof(sMmMat) * m->numMats);
    for (i = 0; i < m->numMats; ++i) {
        const uchar *s = d + matOff + i * matSize;
        ulong at = m->version >= 2 ? 36 : 20;
        char name[17];

        memcpy(name, s, 16);
        name[16] = 0;
        m->mats[i].type = s[at + 4];
        m->mats[i].ipal = LE32(s + at);
        if (m->mats[i].type == 0) {
            m->mats[i].texture = LoadTexture(s_pMesh, name);
            if (m->mats[i].texture == NULL)
                ThiefLogAlways("objmodel: mesh texture %s missing", name);
        }
    }
    m->smatsegs = (sMmSmatseg *)Alloc0(sizeof(sMmSmatseg) * m->numSmatsegs);
    for (i = 0; i < m->numSmatsegs; ++i) {
        const uchar *s = d + smatsegOff + i * 16;
        sMmSmatseg *g = &m->smatsegs[i];

        g->pgons = LE16(s);
        g->pgonStart = LE16(s + 2);
        g->verts = LE16(s + 4);
        g->vertStart = LE16(s + 6);
        g->weightStart = LE16(s + 8);
        g->mat = LE16(s + 12);
        g->seg = LE16(s + 14);
        if (g->pgonStart + g->pgons > m->numPgons || g->vertStart + g->verts > m->numVerts || g->seg >= m->numSegs ||
            g->mat >= m->numMats ||
            ((m->segs[g->seg].flags & MM_SEG_STRETCHY) && g->weightStart + g->verts > m->numWeights)) {
            FreeMesh(m);
            return NULL;
        }
    }
    m->pgons = (sMmPgon *)Alloc0(sizeof(sMmPgon) * m->numPgons);
    for (i = 0; i < m->numPgons; ++i) {
        const uchar *s = d + pgonOff + i * 16;
        sMmPgon *p = &m->pgons[i];

        for (k = 0; k < 3; ++k)
            p->v[k] = LE16(s + k * 2);
        p->mat = LE16(s + 6);
        p->d = LEFloat(s + 8);
        p->norm = LE16(s + 12);
        if (p->v[0] >= m->numVerts || p->v[1] >= m->numVerts || p->v[2] >= m->numVerts || p->norm >= norms) {
            FreeMesh(m);
            return NULL;
        }
    }
    m->norms = (mxs_vector *)Alloc0(sizeof(mxs_vector) * (norms ? norms : 1));
    for (i = 0; i < norms; ++i)
        LEVector(d + normOff + i * 12, &m->norms[i]);
    m->verts = (mxs_vector *)Alloc0(sizeof(mxs_vector) * m->numVerts);
    m->uvns = (sMmUvn *)Alloc0(sizeof(sMmUvn) * m->numVerts);
    for (i = 0; i < m->numVerts; ++i) {
        LEVector(d + vertOff + i * 12, &m->verts[i]);
        m->uvns[i].u = LEFloat(d + uvnOff + i * 12);
        m->uvns[i].v = LEFloat(d + uvnOff + i * 12 + 4);
        UnpackNormal(LE32(d + uvnOff + i * 12 + 8), &m->uvns[i].norm);
    }
    m->weights = (float *)Alloc0(sizeof(float) * m->numWeights);
    for (i = 0; i < m->numWeights; ++i)
        m->weights[i] = LEFloat(d + weightOff + i * 4);
    return m;
}

sMmModel *ObjModelGetMesh(const char *name)
{
    char file[32];
    IStoreStream *stream;
    uchar *data;
    long size;
    sMeshSlot *slot;
    int i;

    for (i = 0; i < s_nMeshes; ++i)
        if (strcasecmp(s_aMesh[i].name, name) == 0)
            return s_aMesh[i].mesh;
    if (s_nMeshes == MAX_MODELS)
        return NULL;
    slot = &s_aMesh[s_nMeshes++];
    strncpy(slot->name, name, sizeof(slot->name) - 1);
    slot->name[sizeof(slot->name) - 1] = 0;
    slot->mesh = NULL;
    sprintf(file, "%.15s.bin", name);
    if ((stream = OpenStream(s_pMesh, NULL, file)) == NULL) {
        ThiefLogAlways("objmodel: %s not in mesh.crf either", file);
        return NULL;
    }
    size = stream->GetSize();
    data = (uchar *)f_malloc((size_t)(size > 0 ? size : 1));
    if (data && size > 0 && stream->Read(size, (char *)data) == size) {
        slot->mesh = ParseMesh(data, (ulong)size);
        if (slot->mesh)
            memcpy(slot->mesh->name, slot->name, sizeof(slot->mesh->name));
    }
    stream->Close();
    stream->Release();
    if (data)
        f_free(data);
    if (slot->mesh == NULL)
        ThiefLogAlways("objmodel: mesh %s is broken", file);
    return slot->mesh;
}
