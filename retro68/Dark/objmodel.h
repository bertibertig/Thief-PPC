// Thief PPC: the object models (render\objmodel.c): the md library's
// models (mds.h, .bin files "LGMD" versions 3 and 4) from res\obj.crf and
// the mm library's meshes (mms.h, "LGMM" version 1 and 2, the creatures)
// from res\mesh.crf, each with its textures (GIF, txt16\ or txt\ of its
// archive), read field by field into native structures.
#ifndef OBJMODEL_H
#define OBJMODEL_H

#include "lg.h"
#include "grs.h"
#include "wrdb.h"

class cZipStorage;

// mds_subobj: _mde_sub
enum { MD_SUB_NONE, MD_SUB_ROT, MD_SUB_SLIDE };

struct sMdSubobj {
    uchar type;
    long parm;
    float mat[9];               // mxs_trans: columns (images of x, y, z)
    mxs_vector vec;             // and offset
    short child, next;
    ushort point_start, point_num;
    ushort light_start, light_num;
    ushort norm_start, norm_num;
};

// mds_mat (type 0 texture, 1 colour) with the auxiliary mds_amat.
struct sMdMat {
    uchar type;
    uchar num;                  // the slot polygons name it by
    ulong ipal;                 // colours: RGB 5:5:5 for the inverse palette
    float trans, illum;
    grs_bitmap *texture;        // mip levels as texmem's, NULL when missing
};

// mds_light: a vertex normal of a material at a point.
struct sMdLight {
    ushort mat, point;
    mxs_vector norm;
};

// mds_pgon; verts: num vertex indices, num light indices, num uv indices
// (texture mapped only).
#define MD_PGON_PRIM_MASK 0x07
#define MD_PGON_LIGHT_ON 0x18
#define MD_PGON_COLOR_MASK 0x60
#define MD_PGON_PRIM_SOLID 1
#define MD_PGON_PRIM_WIRE 2
#define MD_PGON_PRIM_TMAP 3
#define MD_PGON_COLOR_PAL 0x20
#define MD_PGON_COLOR_VCOL 0x40

struct sMdPgon {
    ushort data;                // texture slot, palette index or vcolour
    uchar type, num;
    ushort norm;
    float d;
    const ushort *verts;
    uchar mat;                  // version 4: material index, else 0xFF
};

// The BSP nodes stay the file's byte array (little-endian) that the
// renderer interprets like render_node_b2f; polygons are named by
// their byte offset in the file's polygon list, pgonAt maps it.
enum { MD_NODE_RAW, MD_NODE_SPLIT, MD_NODE_CALL, MD_NODE_VCALL, MD_NODE_SUBOBJ };

struct sMdModel {
    char name[16];
    ulong version;
    float radius;
    mxs_vector bmin, bmax;
    int numPgons, numPoints, numLights, numNorms, numUvs, numMats, numSubobjs;
    sMdSubobj *subobjs;
    sMdMat *mats;
    mxs_vector *points;
    sMdLight *lights;
    mxs_vector *norms;
    float *uvs;                 // u, v pairs, 1.0 = the texture's size
    sMdPgon *pgons;
    ushort *pgonVerts;
    uchar *nodes;
    ulong nodeSize;
    short *pgonAt;              // polygon byte offset -> index, -1 none
    ulong pgonBytes;
    signed char slotMat[256];   // material slot -> material, -1 none
};

// mms_segment: the vertices of one joint; stretchy ones bend between the
// joint and its parent by the vertices' weights.
#define MM_SEG_STRETCHY 0x01

struct sMmSeg {
    uchar joint, flags;
};

// mms_smatr: texture (type 0) or colour (type 1, RGB 5:5:5 in ipal).
struct sMmMat {
    uchar type;
    ulong ipal;
    grs_bitmap *texture;
};

// mms_smatseg: the polygons and vertices of one material in one segment.
struct sMmSmatseg {
    ushort pgons, pgonStart, verts, vertStart, weightStart;
    ushort mat, seg;
};

// mms_pgon: a triangle with its plane (normal index, d) in the space of
// its segment.
struct sMmPgon {
    ushort v[3];
    ushort mat;
    float d;
    ushort norm;
};

// mms_uvn: the vertex's texture position and its normal (packed 10:10:10
// like the md lights).
struct sMmUvn {
    float u, v;
    mxs_vector norm;
};

struct sMmModel {
    char name[16];
    ulong version;
    float radius;
    int numSegs, numMats, numSmatsegs, numPgons, numVerts, numWeights;
    sMmSeg *segs;
    sMmMat *mats;
    sMmSmatseg *smatsegs;
    sMmPgon *pgons;
    mxs_vector *norms;
    mxs_vector *verts;           // in the space of the vertex's joint
    sMmUvn *uvns;
    float *weights;
};

// Opens obj.crf and mesh.crf (TRUE when obj.crf is there) and the palette
// slot of the object textures; models load on first use and stay until
// ObjModelFreeAll.
int ObjModelInit(cZipStorage *obj, cZipStorage *mesh);
// A mesh by name (P$ModelName) from mesh.crf, NULL when missing or broken.
sMmModel *ObjModelGetMesh(const char *name);
// A model by name (P$ModelName), NULL when the file is missing or broken
// (or a mesh: ObjModelGetMesh).
sMdModel *ObjModelGet(const char *name);
void ObjModelFreeAll(void);
// Node fields (little-endian, unaligned).
ushort ObjModelNodeU16(const sMdModel *m, ulong offset);
float ObjModelNodeFloat(const sMdModel *m, ulong offset);
// The palette index of a colour material's RGB 5:5:5 (grd_ipal).
uchar ObjModelColour(ulong ipal);

#endif
