// Thief PPC: src\physics\phmodobb.cpp (Dromed.exe module phmodobb.obj),
// the oriented bounding box model (cPhysOBBModel): its part of a
// PHYS_SYSTEM record and its faces. An OBB has six submodels, one per
// face: 0..2 along the +x, +y, +z axes of its facing, 3..5 the opposite
// ones. Doors, crates and furniture are OBBs.
//
// Its terrain collisions and distances are not here (none in 1.37
// either: CheckTerrainCollision returns FALSE). Of the OBBs only doors
// move (doorphys.cpp); the face cache is dropped when one does.

#include "phmod.h"

#include <math.h>
#include <string.h>

#include "thief_platform.h"

static float FloatAt(const uchar *b)
{
    uint u = ThiefReadLE32(b);
    float f;

    memcpy(&f, &u, 4);
    return f;
}

static void ReadVector(PhysReadFunc read, mxs_vector *v)
{
    uchar b[12];

    read(b, 12, 1);
    v->x = FloatAt(b);
    v->y = FloatAt(b + 4);
    v->z = FloatAt(b + 8);
}

static int ReadInt(PhysReadFunc read)
{
    uchar b[4];

    read(b, 4, 1);
    return (int)ThiefReadLE32(b);
}

// Dromed.exe 0x0051A6F0 (cPhysOBBModel::cPhysOBBModel(PhysReadWrite),
// after cPhysModel's part): the box's offset (version 24 on), its edge
// lengths, the edge-trigger flag (16 on) and the climbable sides (20 on).
// The submodel offsets (half an edge along each face's axis) follow from
// the edges and are not kept.
void PhysReadOBBModel(sPhysObjModel *model, PhysReadFunc read)
{
    if (g_PhysVersion >= 24)
        ReadVector(read, &model->obbOffset);
    ReadVector(read, &model->edgeLen);
    if (g_PhysVersion >= 16)
        model->edgeTrigger = ReadInt(read) != 0;
    if (g_PhysVersion >= 20)
        model->climbableSides = ReadInt(read);
}

// mx_ang2mat: Rz(heading)·Ry(pitch)·Rx(bank) as its columns m[0..2] (the
// facing's x, y and z axes in the world).
void PhysAngToMat(const mxs_angvec *ang, mxs_vector m[3])
{
    const float k = 2.0f * 3.14159265f / 65536.0f;
    float h = ang->tz * k, p = ang->ty * k, b = ang->tx * k;
    float ch = cosf(h), sh = sinf(h), cp = cosf(p), sp = sinf(p), cb = cosf(b), sb = sinf(b);

    m[0].x = ch * cp;
    m[0].y = sh * cp;
    m[0].z = -sp;
    m[1].x = ch * sp * sb - sh * cb;
    m[1].y = sh * sp * sb + ch * cb;
    m[1].z = cp * sb;
    m[2].x = ch * sp * cb + sh * sb;
    m[2].y = sh * sp * cb - ch * sb;
    m[2].z = cp * cb;
}

static mxs_ang RadToAng(float radians)
{
    return (mxs_ang)(long)floorf(radians * (32768.0f / 3.14159265f) + 0.5f);
}

// Dromed.exe 0x005D3C50 (mx_mat2ang): pitch from the x column's z,
// heading from its x and y, bank from the y and z columns' z.
void PhysMatToAng(const mxs_vector m[3], mxs_angvec *ang)
{
    float s = -m[0].z;

    ang->ty = RadToAng(asinf(s > 1 ? 1 : s < -1 ? -1 : s));
    ang->tz = RadToAng(atan2f(m[0].y, m[0].x));
    ang->tx = RadToAng(atan2f(m[1].z, m[2].z));
}

// Dromed.exe 0x0051AA50 (cPhysOBBModel::GetNormals): the faces' outward
// normals. The end-of-frame list of the original is the same while the
// box does not turn.
void PhysOBBGetNormals(const sPhysObjModel *model, mxs_vector normals[6])
{
    mxs_vector m[3];
    int i;

    if (model->obbCached) {
        memcpy(normals, model->obbNormals, sizeof(model->obbNormals));
        return;
    }
    PhysAngToMat(&model->pos.fac, m);
    for (i = 0; i < 3; ++i) {
        normals[i] = m[i];
        normals[i + 3].x = -m[i].x;
        normals[i + 3].y = -m[i].y;
        normals[i + 3].z = -m[i].z;
    }
}

// Dromed.exe 0x0051ABD0 (cPhysOBBModel::GetConstants): each face's plane
// as normal·p = constant, through the box's centre (location plus the
// turned offset) moved half the edge along the normal.
void PhysOBBGetConstants(const sPhysObjModel *model, const mxs_vector normals[6], float constants[6])
{
    const mxs_vector *m = normals; // the first three are the facing's columns
    const mxs_vector &o = model->obbOffset;
    mxs_vector c;
    int i;

    if (model->obbCached) {
        memcpy(constants, model->obbConstants, sizeof(model->obbConstants));
        return;
    }
    c.x = model->pos.loc.vec.x + m[0].x * o.x + m[1].x * o.y + m[2].x * o.z;
    c.y = model->pos.loc.vec.y + m[0].y * o.x + m[1].y * o.y + m[2].y * o.z;
    c.z = model->pos.loc.vec.z + m[0].z * o.x + m[1].z * o.y + m[2].z * o.z;
    for (i = 0; i < 6; ++i) {
        float half = (i % 3 == 0 ? model->edgeLen.x : i % 3 == 1 ? model->edgeLen.y : model->edgeLen.z) / 2;
        const mxs_vector &n = normals[i];

        constants[i] = n.x * (c.x + n.x * half) + n.y * (c.y + n.y * half) + n.z * (c.z + n.z * half);
    }
}

// Port: the faces computed once for a model that does not move (the
// original computes them at each check).
void PhysOBBCacheFaces(sPhysObjModel *model)
{
    model->obbCached = FALSE;
    if (model->type[0] != kPMT_OBB)
        return;
    PhysOBBGetNormals(model, model->obbNormals);
    PhysOBBGetConstants(model, model->obbNormals, model->obbConstants);
    model->obbCached = TRUE;
}

// cPhysOBBModel::GetNormal (inlined in 1.37): one face's normal.
void PhysOBBGetNormal(const sPhysObjModel *model, int side, mxs_vector *normal)
{
    mxs_vector m[3];

    if (model->obbCached) {
        *normal = model->obbNormals[side];
        return;
    }

    PhysAngToMat(&model->pos.fac, m);
    *normal = m[side % 3];
    if (side > 2) {
        normal->x = -normal->x;
        normal->y = -normal->y;
        normal->z = -normal->z;
    }
}
