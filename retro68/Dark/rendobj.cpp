// Thief PPC: the objects of the software portal renderer (Phase 3, m3.3).
//
// Reconstructed from (Dromed.exe addresses):
//
// - Placement: an object is drawn with the cells its world bounding box
//   reaches from the cell of its centre (the object references:
//   CellBinComputeFunc 0x0040D660 with ObjGetWorldBBox,
//   PortalCellsInArea 0x00545570, portal_crosses_bbox 0x005453B0). The
//   original keeps them as object references per cell and
//   draws an object after the nearest of its visible cells, splitting it
//   between cells when a cell's polygons could cover it: portal.c
//   deal_with_unsplit_object, object_in_front, split_object). The port
//   draws each object once after its nearest visible cell, clipped to the
//   union of its visible cells' regions (portal.cpp); there is no
//   splitting.
// - Transform: the object's position and facing (mx_ang2mat: heading
//   about z, pitch about y, bank about x), scaled by P$Scale; subobjects
//   as md_start_subobj (md\render.c 0x00615F50): MD_SUB_ROT and
//   MD_SUB_SLIDE put their trans on the parent's transform, then the
//   joint (all joints are at 0 for now), MD_SUB_NONE keeps the parent's.
// - Polygon order: render_node_b2f (0x006160E0): raw nodes draw their
//   polygons, split nodes draw the side away from the camera first
//   (normal·camera + d < 0: front node, then behind), call nodes draw
//   before, the callee, after; subobject nodes switch subobjects.
// - Polygons (md_render_pgon_render_callback 0x00616A70): drawn when
//   normal·camera + d > 0, lit per vertex (MD_PGON_LIGHT_ON: the light
//   entries after the vertex indices), texture mapped through the
//   material slot's texture (uv indices after the light indices) or
//   solid in a palette colour (MD_PGON_COLOR_PAL: data) or a colour
//   material's (MD_PGON_COLOR_VCOL: mdd_vcolor_tab[data]).
// - Lighting: setup_object_lighting (objlight.c 0x00424D00): ambient
//   from RENDPARAMS, P$ExtraLigh added (not additive: ambient only),
//   kRenderUnlit at full brightness; setup_location_lighting: the static
//   lights in the object's cell's light list (radius and spotlight cone
//   checked) into ml_multi_set_lights_for_object (mlight.c 0x00420B30:
//   up to 8 lights, the 4 strongest within 3 object radii near, the
//   others far, the rest added to the ambient at half strength) and
//   ml_multi_light_cback (0x00420730) per light entry, then
//   md_multi_light_cback's self-illumination (material illum × P$SelfIllum).
//   Lights only count when a ray from the object reaches them
//   (objGetShadows 0x00424AF0, location_sees_light: PortalRaycast,
//   wrcast.cpp); the original's second test against objects that cast
//   shadows (ObjRaycastC with the ObjShadow property) is left out.
// - Meshes (mm library, the creatures' "LGMM" models): the segments
//   posed by the creature's joints (UnportedCreatures.cpp), lit per vertex
//   like the md light entries, the visible triangles drawn farthest first
//   (RenderMesh).
// The objects do not move yet, so their world points, normals and light
// values are computed once per mission.

#include "portal_.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "objmodel.h"
#include "texmem.h"
#include "UnportedCreatures.h"
#include "UnportedObjProps.h"

#define MAX_OBJ_CELLS 24
#define MAX_LIGHTS 32
#define MAX_NEAR 4
#define MAX_USED 8

struct sUsedLight {
    mxs_vector loc;             // near: position, far: direction × bright / dist²
    float bright;
    int near;
};

struct sRendObj {
    const sStandInObject *obj;
    sMdModel *model;            // or
    sMmModel *mesh;
    float radius;
    mxs_vector bmin, bmax;      // world bounding box
    short cells[MAX_OBJ_CELLS];
    int numCells;
    mxs_vector *world;          // points (mesh: vertices)
    mxs_vector *normal;         // polygon normals in world space (mesh: per polygon)
    float *normalOffset;        // normal·(subobject origin) (mesh: minus the plane's d)
    float *light;               // per light entry (mesh: vertex), 0..1
    // The lights chosen for the object (ml_multi_set_lights_for_object).
    sUsedLight used[MAX_USED];
    int numUsed, ambientOnly, unlit;
    float ambient;
    int animated;               // a creature whose motion plays
    ulong stamp;                // the frame its mesh was posed for
    ulong moves;                // the creature's motion its cells are for
};

// A mesh polygon to draw and its depth (sortpoly.c: the sum of the
// vertices' camera depths, the farthest first).
struct sSortPgon {
    float depth;
    int index;
};

static sRendObj *s_pObj;
static int s_nObj;
static int s_nShadowed, s_nLit;
static ulong s_nStamp;                 // bumped when the creatures move

// Camera-space points and the normals' camera side of the object drawn.
static sPortalPoint *s_pCam;
static float *s_pSide;
static int s_nCamSize, s_nSideSize;
static sSortPgon *s_pSort;
static int s_nSortSize;

struct sTrans {
    float m[9];                 // columns
    mxs_vector v;
};

static void TransPoint(const sTrans *t, const mxs_vector *p, mxs_vector *out)
{
    out->x = t->m[0] * p->x + t->m[3] * p->y + t->m[6] * p->z + t->v.x;
    out->y = t->m[1] * p->x + t->m[4] * p->y + t->m[7] * p->z + t->v.y;
    out->z = t->m[2] * p->x + t->m[5] * p->y + t->m[8] * p->z + t->v.z;
}

static void TransMul(const sTrans *a, const sTrans *b, sTrans *out)
{
    sTrans r;
    int c, k;

    for (c = 0; c < 3; ++c)
        for (k = 0; k < 3; ++k)
            r.m[c * 3 + k] = a->m[k] * b->m[c * 3] + a->m[3 + k] * b->m[c * 3 + 1] + a->m[6 + k] * b->m[c * 3 + 2];
    TransPoint(a, &b->v, &r.v);
    *out = r;
}

// The inverse transpose of the 3x3 part, for normals.
static void NormalMatrix(const sTrans *t, float n[9])
{
    const float *m = t->m;
    float det = m[0] * (m[4] * m[8] - m[7] * m[5]) - m[3] * (m[1] * m[8] - m[7] * m[2]) +
                m[6] * (m[1] * m[5] - m[4] * m[2]);
    float inv;

    if (det == 0)
        det = 1;
    inv = 1.0f / det;
    // The cofactors: entry (row k, column c) of the inverse transpose is
    // cofactor (k, c) / det, stored by columns like m.
    n[0] = (m[4] * m[8] - m[7] * m[5]) * inv;
    n[3] = (m[7] * m[2] - m[1] * m[8]) * inv;
    n[6] = (m[1] * m[5] - m[4] * m[2]) * inv;
    n[1] = (m[6] * m[5] - m[3] * m[8]) * inv;
    n[4] = (m[0] * m[8] - m[6] * m[2]) * inv;
    n[7] = (m[3] * m[2] - m[0] * m[5]) * inv;
    n[2] = (m[3] * m[7] - m[6] * m[4]) * inv;
    n[5] = (m[6] * m[1] - m[0] * m[7]) * inv;
    n[8] = (m[0] * m[4] - m[3] * m[1]) * inv;
}

// Plane normals keep their length (the polygons' d is in model units),
// light normals are made unit length.
static void NormalTrans(const float n[9], const mxs_vector *in, mxs_vector *out, int unit)
{
    float x = n[0] * in->x + n[3] * in->y + n[6] * in->z;
    float y = n[1] * in->x + n[4] * in->y + n[7] * in->z;
    float z = n[2] * in->x + n[5] * in->y + n[8] * in->z;
    float len = unit ? sqrtf(x * x + y * y + z * z) : 1.0f;

    if (len > 0)
        len = 1.0f / len;
    out->x = x * len;
    out->y = y * len;
    out->z = z * len;
}

// mx_ang2mat with the scale: columns R * S.
static void ObjectTrans(const sStandInObject *o, sTrans *t)
{
    float b = o->bank * (float)(2 * M_PI / 65536.0), p = o->pitch * (float)(2 * M_PI / 65536.0),
          h = o->heading * (float)(2 * M_PI / 65536.0);
    float cb = cosf(b), sb = sinf(b), cp = cosf(p), sp = sinf(p), ch = cosf(h), sh = sinf(h);

    // Rz(h) * Ry(p) * Rx(b), columns.
    t->m[0] = ch * cp;
    t->m[1] = sh * cp;
    t->m[2] = -sp;
    t->m[3] = ch * sp * sb - sh * cb;
    t->m[4] = sh * sp * sb + ch * cb;
    t->m[5] = cp * sb;
    t->m[6] = ch * sp * cb + sh * sb;
    t->m[7] = sh * sp * cb - ch * sb;
    t->m[8] = cp * cb;
    t->m[0] *= o->scale.x;
    t->m[1] *= o->scale.x;
    t->m[2] *= o->scale.x;
    t->m[3] *= o->scale.y;
    t->m[4] *= o->scale.y;
    t->m[5] *= o->scale.y;
    t->m[6] *= o->scale.z;
    t->m[7] *= o->scale.z;
    t->m[8] *= o->scale.z;
    t->v = o->pos;
}

// traverse_subobjs: parents before children, each subobject's points,
// normals and light normals into world space.
static void TransformSubobj(sRendObj *r, const sTrans *parent, int i, int depth)
{
    const sMdModel *m = r->model;

    while (i >= 0 && i < m->numSubobjs && depth < 32) {
        const sMdSubobj *s = &m->subobjs[i];
        sTrans t = *parent;
        float nm[9];
        int k;

        if (s->type == MD_SUB_ROT || s->type == MD_SUB_SLIDE) {
            sTrans local;

            memcpy(local.m, s->mat, sizeof(local.m));
            local.v = s->vec;
            TransMul(parent, &local, &t);
        }
        NormalMatrix(&t, nm);
        for (k = s->point_start; k < s->point_start + s->point_num && k < m->numPoints; ++k)
            TransPoint(&t, &m->points[k], &r->world[k]);
        for (k = s->norm_start; k < s->norm_start + s->norm_num && k < m->numNorms; ++k) {
            NormalTrans(nm, &m->norms[k], &r->normal[k], FALSE);
            r->normalOffset[k] = r->normal[k].x * t.v.x + r->normal[k].y * t.v.y + r->normal[k].z * t.v.z;
        }
        // The light entries' normals, kept in r->light until lit.
        for (k = s->light_start; k < s->light_start + s->light_num && k < m->numLights; ++k) {
            mxs_vector n;

            NormalTrans(nm, &m->lights[k].norm, &n, TRUE);
            r->light[k * 3] = n.x;
            r->light[k * 3 + 1] = n.y;
            r->light[k * 3 + 2] = n.z;
        }
        TransformSubobj(r, &t, s->child, depth + 1);
        i = s->next;
        ++depth;
    }
}

// mm_transform_seg_any (0x0062C840) for every segment: a creature's
// joints come from its pose (cCreature::MeshJointPosCallback 0x00540940:
// the joint's position and orientation; MeshStretchyJointCallback
// 0x005409E0: the joint's position,
// its parent's orientation and its relative orientation, by which
// mm_transform_weighted_data_chunk turns each vertex as far as its
// weight). Meshes on objects that are no creature take the object's
// transform for every joint. Vertex normals go into r->light until lit.
static void TransformMesh(sRendObj *r, const sTrans *object)
{
    const sMmModel *m = r->mesh;
    const sStandInCreature *c = StandInCreature(r->obj->obj);
    float nm[9], sum = 0;
    int i, k;

    NormalMatrix(object, nm);
    for (i = 0; i < m->numSmatsegs; ++i) {
        const sMmSmatseg *g = &m->smatsegs[i];
        const sMmSeg *seg = &m->segs[g->seg];
        int joint = seg->joint;
        sTrans t = *object;
        float tn[9];

        memcpy(tn, nm, sizeof(tn));
        if (c && joint < c->numJoints) {
            int stretchy = (seg->flags & MM_SEG_STRETCHY) && c->parent;

            memcpy(t.m, c->orient[stretchy ? c->parent[joint] : joint], sizeof(t.m));
            memcpy(tn, t.m, sizeof(tn));
            t.v = c->joint[joint];
            if (stretchy) {
                for (k = g->vertStart; k < g->vertStart + g->verts; ++k) {
                    sTrans b;
                    mxs_vector v;

                    CretSlerpMatrix(b.m, c->rel[joint], m->weights[g->weightStart + k - g->vertStart]);
                    b.v.x = b.v.y = b.v.z = 0;
                    TransPoint(&b, &m->verts[k], &v);
                    TransPoint(&t, &v, &r->world[k]);
                    TransPoint(&b, &m->uvns[k].norm, &v);
                    NormalTrans(t.m, &v, &v, TRUE);
                    r->light[k * 3] = v.x;
                    r->light[k * 3 + 1] = v.y;
                    r->light[k * 3 + 2] = v.z;
                }
                continue;
            }
        }
        for (k = g->vertStart; k < g->vertStart + g->verts; ++k) {
            mxs_vector n;

            TransPoint(&t, &m->verts[k], &r->world[k]);
            NormalTrans(tn, &m->uvns[k].norm, &n, TRUE);
            r->light[k * 3] = n.x;
            r->light[k * 3 + 1] = n.y;
            r->light[k * 3 + 2] = n.z;
        }
        for (k = g->pgonStart; k < g->pgonStart + g->pgons; ++k) {
            const sMmPgon *p = &m->pgons[k];
            const mxs_vector *a = &m->verts[p->v[0]], *b = &m->verts[p->v[1]], *d = &m->verts[p->v[2]];
            const mxs_vector *n = &m->norms[p->norm];

            NormalTrans(tn, n, &r->normal[k], FALSE);
            r->normalOffset[k] = r->normal[k].x * t.v.x + r->normal[k].y * t.v.y + r->normal[k].z * t.v.z - p->d;
            // The winding against the stored normal, for the stretchy
            // polygons below.
            sum += ((b->y - a->y) * (d->z - a->z) - (b->z - a->z) * (d->y - a->y)) * n->x +
                   ((b->z - a->z) * (d->x - a->x) - (b->x - a->x) * (d->z - a->z)) * n->y +
                   ((b->x - a->x) * (d->y - a->y) - (b->y - a->y) * (d->x - a->x)) * n->z;
        }
    }
    // mm_transform_stretchy_normals (0x0062C620): the stretchy polygons' facing from
    // their transformed vertices (the original on the screen, the port by
    // the plane through them).
    for (i = 0; i < m->numSmatsegs; ++i) {
        const sMmSmatseg *g = &m->smatsegs[i];

        if (!(c && m->segs[g->seg].joint < c->numJoints && (m->segs[g->seg].flags & MM_SEG_STRETCHY) && c->parent))
            continue;
        for (k = g->pgonStart; k < g->pgonStart + g->pgons; ++k) {
            const sMmPgon *p = &m->pgons[k];
            const mxs_vector *a = &r->world[p->v[0]], *b = &r->world[p->v[1]], *d = &r->world[p->v[2]];
            mxs_vector *n = &r->normal[k];

            n->x = (b->y - a->y) * (d->z - a->z) - (b->z - a->z) * (d->y - a->y);
            n->y = (b->z - a->z) * (d->x - a->x) - (b->x - a->x) * (d->z - a->z);
            n->z = (b->x - a->x) * (d->y - a->y) - (b->y - a->y) * (d->x - a->x);
            if (sum < 0) {
                n->x = -n->x;
                n->y = -n->y;
                n->z = -n->z;
            }
            r->normalOffset[k] = n->x * a->x + n->y * a->y + n->z * a->z;
        }
    }
}

static float Dist2(const mxs_vector *a, const mxs_vector *b)
{
    float x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;

    return x * x + y * y + z * z;
}

// portal_evaluate_spotlight (portlit.c)
static float Spotlight(const mxs_vector *loc, const mls_multi_light *l)
{
    mxs_vector d;
    float len, dot;

    d.x = loc->x - l->loc.x;
    d.y = loc->y - l->loc.y;
    d.z = loc->z - l->loc.z;
    len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
    if (len == 0)
        return 1;
    dot = (d.x * l->dir.x + d.y * l->dir.y + d.z * l->dir.z) / len;
    if (dot >= l->inner)
        return 1;
    if (dot <= l->outer)
        return 0;
    return (dot - l->outer) / (l->inner - l->outer);
}

// The light entries: the md model's light entries, a mesh's vertices.
static int LightCount(const sRendObj *r)
{
    return r->mesh ? r->mesh->numVerts : r->model->numLights;
}

static mxs_vector LightPoint(const sRendObj *r, int k)
{
    if (r->mesh)
        return r->world[k];
    return r->model->lights[k].point < r->model->numPoints ? r->world[r->model->lights[k].point] : r->obj->pos;
}

// md_multi_light_cback's self-illumination of version 4 materials (the
// meshes' version 2 materials are not read for it yet).
static float LightIllum(const sRendObj *r, int k)
{
    if (r->mesh || r->model->lights[k].mat >= r->model->numMats)
        return 0;
    return r->model->mats[r->model->lights[k].mat].illum * r->obj->selfIllum;
}

// The lights for the object at its position (once: the objects do not
// move; a creature's vertices move but its lights stay those of its
// position).
static void ChooseLights(sRendObj *r)
{
    const sStandInObject *o = r->obj;
    mls_multi_light in[MAX_LIGHTS];
    sUsedLight *used = r->used;
    float farBright[MAX_LIGHTS], total = 0, added = 0, ambient = StandInMissionAmbient();
    uchar order[MAX_LIGHTS], isNear[MAX_LIGHTS];
    int n = 0, numUsed = 0, numNear = 0, i, j;
    Location loc;
    int cell;

    r->ambientOnly = r->unlit = FALSE;
    r->numUsed = 0;
    if (o->hasExtraLight) {
        ambient += o->extraLight;
        if (ambient > 1.0f)
            ambient = 1.0f;
        if (!o->extraAdditive)
            r->ambientOnly = TRUE;
    }
    if (o->renderType == kRenderUnlit) {
        r->unlit = TRUE;
        return;
    }
    loc.vec = o->pos;
    loc.cell = -1;
    loc.hint = -1;
    cell = ComputeCellForLocation(&loc);
    // setup_location_lighting: the cell's lights (lt[0] is the count).
    if (cell >= 0 && wr_cell[cell]->light_indices) {
        const ushort *lt = wr_cell[cell]->light_indices;

        for (i = 1; i <= lt[0] && n < MAX_LIGHTS; ++i) {
            const mls_multi_light *l;

            if (lt[i] >= num_light)
                continue;
            l = &light_data[lt[i]];
            // objGetShadows: only the lights a ray reaches.
            if (!PortalRaycast(cell, &o->pos, &l->loc)) {
                ++s_nShadowed;
                continue;
            }
            if (l->radius != 0 && Dist2(&o->pos, &l->loc) > l->radius * l->radius)
                continue;
            ++s_nLit;
            in[n] = *l;
            if (l->inner != -1.0f) {
                float scale = Spotlight(&o->pos, l);

                if (scale == 0)
                    continue;
                in[n].bright *= scale;
            }
            ++n;
        }
    }
    // ml_multi_set_lights_for_object
    for (i = 0; i < n; ++i) {
        float mag = sqrtf(Dist2(&in[i].loc, &o->pos));

        if (mag < 0.0001f)
            mag = 0.0001f;
        isNear[i] = mag < r->radius * 3.0f;
        farBright[i] = in[i].bright / mag;
        total += farBright[i];
        order[i] = (uchar)i;
    }
    for (i = 1; i < n; ++i)
        for (j = i; j > 0 && farBright[order[j - 1]] < farBright[order[j]]; --j) {
            uchar t = order[j];

            order[j] = order[j - 1];
            order[j - 1] = t;
        }
    for (i = 0; i < n && i < MAX_USED; ++i) {
        const mls_multi_light *l = &in[order[i]];
        sUsedLight *u = &used[numUsed++];

        if (isNear[order[i]] && numNear < MAX_NEAR) {
            u->loc = l->loc;
            u->bright = l->bright;
            u->near = TRUE;
            ++numNear;
        } else {
            float d2 = Dist2(&l->loc, &o->pos);

            u->loc.x = (l->loc.x - o->pos.x) * l->bright / d2;
            u->loc.y = (l->loc.y - o->pos.y) * l->bright / d2;
            u->loc.z = (l->loc.z - o->pos.z) * l->bright / d2;
            u->bright = l->bright;
            u->near = FALSE;
        }
        added += farBright[order[i]];
        if (added > total * 0.95f) {
            ++i;
            break;
        }
    }
    for (; i < n; ++i)
        ambient += farBright[order[i]] * 0.5f;
    r->numUsed = numUsed;
    r->ambient = ambient;
}

// ml_multi_light_cback per light entry (normals waiting in r->light).
static void ShadeObject(sRendObj *r)
{
    const sUsedLight *used = r->used;
    float ambient = r->ambient;
    int count = LightCount(r), numUsed = r->numUsed, ambientOnly = r->ambientOnly, i, k;

    if (r->unlit) {
        for (k = 0; k < count; ++k)
            r->light[k] = 1.0f;
        return;
    }
    for (k = 0; k < count; ++k) {
        mxs_vector nrm, p;
        float out = ambient, illum;

        nrm.x = r->light[k * 3];
        nrm.y = r->light[k * 3 + 1];
        nrm.z = r->light[k * 3 + 2];
        p = LightPoint(r, k);
        if (!ambientOnly)
            for (i = 0; i < numUsed; ++i) {
                const sUsedLight *u = &used[i];
                float lt;

                if (u->near) {
                    mxs_vector d;

                    d.x = u->loc.x - p.x;
                    d.y = u->loc.y - p.y;
                    d.z = u->loc.z - p.z;
                    lt = nrm.x * d.x + nrm.y * d.y + nrm.z * d.z;
                    if (lt > 0)
                        out += lt / (d.x * d.x + d.y * d.y + d.z * d.z) * u->bright;
                } else {
                    lt = nrm.x * u->loc.x + nrm.y * u->loc.y + nrm.z * u->loc.z;
                    if (lt > 0)
                        out += lt;
                }
            }
        if (out > 1.0f)
            out = 1.0f;
        else if (out < 0)
            out = 0;
        illum = LightIllum(r, k);
        if (illum > 0) {
            out += illum;
            if (out > 1.0f)
                out = 1.0f;
        }
        r->light[k * 3] = out;
    }
    // Compact: one value per entry.
    for (k = 0; k < count; ++k)
        r->light[k] = r->light[k * 3];
}

// portal_crosses_bbox: is the portal partly inside the box? The box
// must straddle the portal's plane and no side of the box may have all of
// the portal's vertices outside it (conservative, as the original).
static int PortalCrossesBox(const PortalCell *c, const PortalPolygon *p, int voff, const mxs_vector *mn,
                            const mxs_vector *mx)
{
    const PortalPlane *plane = &c->plane_list[p->planeid];
    float lo, hi;
    int code = 63, i;

    lo = (plane->normal.x < 0 ? mx->x : mn->x) * plane->normal.x +
         (plane->normal.y < 0 ? mx->y : mn->y) * plane->normal.y +
         (plane->normal.z < 0 ? mx->z : mn->z) * plane->normal.z + plane->plane_constant;
    hi = (plane->normal.x < 0 ? mn->x : mx->x) * plane->normal.x +
         (plane->normal.y < 0 ? mn->y : mx->y) * plane->normal.y +
         (plane->normal.z < 0 ? mn->z : mx->z) * plane->normal.z + plane->plane_constant;
    if (lo > 0 || hi < 0)
        return FALSE;
    for (i = 0; i < p->num_vertices; ++i) {
        const mxs_vector *v = &c->vpool[c->vertex_list[voff + i]];

        if (v->x > mn->x)
            code &= ~1;
        if (v->x < mx->x)
            code &= ~2;
        if (v->y > mn->y)
            code &= ~4;
        if (v->y < mx->y)
            code &= ~8;
        if (v->z > mn->z)
            code &= ~16;
        if (v->z < mx->z)
            code &= ~32;
    }
    return code == 0;
}

// The model's bounding box turned into a world-aligned box
// (ObjGetWorldBBox).
static void WorldBox(sRendObj *r, const sTrans *t)
{
    const sMdModel *m = r->model;
    int i;

    if (r->mesh) {
        // The vertices as posed (the creature's bounding data).
        r->bmin = r->bmax = r->obj->pos;
        for (i = 0; i < r->mesh->numVerts; ++i) {
            const mxs_vector *w = &r->world[i];

            if (w->x < r->bmin.x)
                r->bmin.x = w->x;
            if (w->y < r->bmin.y)
                r->bmin.y = w->y;
            if (w->z < r->bmin.z)
                r->bmin.z = w->z;
            if (w->x > r->bmax.x)
                r->bmax.x = w->x;
            if (w->y > r->bmax.y)
                r->bmax.y = w->y;
            if (w->z > r->bmax.z)
                r->bmax.z = w->z;
        }
        return;
    }
    for (i = 0; i < 8; ++i) {
        mxs_vector corner, w;

        corner.x = i & 1 ? m->bmax.x : m->bmin.x;
        corner.y = i & 2 ? m->bmax.y : m->bmin.y;
        corner.z = i & 4 ? m->bmax.z : m->bmin.z;
        TransPoint(t, &corner, &w);
        if (i == 0) {
            r->bmin = r->bmax = w;
            continue;
        }
        if (w.x < r->bmin.x)
            r->bmin.x = w.x;
        if (w.y < r->bmin.y)
            r->bmin.y = w.y;
        if (w.z < r->bmin.z)
            r->bmin.z = w.z;
        if (w.x > r->bmax.x)
            r->bmax.x = w.x;
        if (w.y > r->bmax.y)
            r->bmax.y = w.y;
        if (w.z > r->bmax.z)
            r->bmax.z = w.z;
    }
}

// PortalCellsInArea: the cells reachable from the centre's cell through
// portals that cross the box.
static void FindCells(sRendObj *r)
{
    Location loc;
    int cell, head = 0, i;

    loc.vec = r->obj->pos;
    loc.cell = -1;
    loc.hint = -1;
    cell = ComputeCellForLocation(&loc);
    r->numCells = 0;
    if (cell < 0)
        return;
    r->cells[r->numCells++] = (short)cell;
    while (head < r->numCells) {
        PortalCell *c = wr_cell[r->cells[head++]];
        int first = c->num_polys - c->num_portal_polys, voff = 0;

        for (i = 0; i < first; ++i)
            voff += c->poly_list[i].num_vertices;
        for (i = first; i < c->num_polys && r->numCells < MAX_OBJ_CELLS; voff += c->poly_list[i].num_vertices, ++i) {
            const PortalPolygon *p = &c->poly_list[i];
            int dest = p->destination, k;

            for (k = 0; k < r->numCells && r->cells[k] != dest; ++k)
                ;
            if (k < r->numCells || dest >= wr_num_cells || !PortalCrossesBox(c, p, voff, &r->bmin, &r->bmax))
                continue;
            r->cells[r->numCells++] = (short)dest;
        }
    }
}

void rendobj_free(void)
{
    int i;

    for (i = 0; i < s_nObj; ++i) {
        f_free(s_pObj[i].world);
        f_free(s_pObj[i].normal);
        f_free(s_pObj[i].normalOffset);
        f_free(s_pObj[i].light);
    }
    if (s_pObj)
        f_free(s_pObj);
    s_pObj = NULL;
    s_nObj = 0;
}

// Grows a per-polygon or per-point buffer to n entries.
static void *Grow(void *p, int *size, int n, size_t entry)
{
    if (*size >= n)
        return p;
    if (p)
        f_free(p);
    *size = n;
    return f_malloc(entry * (n > 0 ? n : 1));
}

void rendobj_init_mission(void)
{
    int i, count = StandInObjectCount(), polys = 0, cells = 0;
    DWORD start = GetTickCount();

    rendobj_free();
    s_nShadowed = s_nLit = 0;
    if (count == 0)
        return;
    s_pObj = (sRendObj *)f_malloc(sizeof(sRendObj) * count);
    for (i = 0; i < count; ++i) {
        const sStandInObject *o = StandInObject(i);
        sMdModel *m = ObjModelGet(o->model);
        sMmModel *mesh = m ? NULL : ObjModelGetMesh(o->model);
        sRendObj *r = &s_pObj[s_nObj];
        float s = o->scale.x;
        sTrans t;

        if (o->scale.y > s)
            s = o->scale.y;
        if (o->scale.z > s)
            s = o->scale.z;
        if (mesh) {
            int nv = mesh->numVerts, np = mesh->numPgons;

            memset(r, 0, sizeof(*r));
            r->obj = o;
            r->mesh = mesh;
            r->radius = mesh->radius * s;
            r->world = (mxs_vector *)f_malloc(sizeof(mxs_vector) * (nv + 1));
            r->normal = (mxs_vector *)f_malloc(sizeof(mxs_vector) * (np + 1));
            r->normalOffset = (float *)f_malloc(sizeof(float) * (np + 1));
            r->light = (float *)f_malloc(sizeof(float) * 3 * (nv + 1));
            ObjectTrans(o, &t);
            TransformMesh(r, &t);
            ChooseLights(r);
            ShadeObject(r);
            r->animated = StandInCreatureAnimated(o->obj);
            r->stamp = s_nStamp;
            r->moves = (ulong)-1;       // the first update widens the box
            WorldBox(r, &t);
            FindCells(r);
            if (r->numCells == 0) {
                ThiefLog("rendobj: obj %ld mesh %s outside the world", o->obj, o->model);
                f_free(r->world);
                f_free(r->normal);
                f_free(r->normalOffset);
                f_free(r->light);
                continue;
            }
            ThiefLog("rendobj: obj %ld mesh %s, %d cells, box %.1f %.1f %.1f .. %.1f %.1f %.1f", o->obj, o->model,
                     r->numCells, r->bmin.x, r->bmin.y, r->bmin.z, r->bmax.x, r->bmax.y, r->bmax.z);
            polys += np;
            cells += r->numCells;
            s_pCam = (sPortalPoint *)Grow(s_pCam, &s_nCamSize, nv, sizeof(sPortalPoint));
            s_pSort = (sSortPgon *)Grow(s_pSort, &s_nSortSize, np, sizeof(sSortPgon));
            ++s_nObj;
            continue;
        }
        if (m == NULL || m->numSubobjs == 0)
            continue;
        memset(r, 0, sizeof(*r));
        r->obj = o;
        r->model = m;
        r->radius = m->radius * s;
        r->world = (mxs_vector *)f_malloc(sizeof(mxs_vector) * (m->numPoints + 1));
        r->normal = (mxs_vector *)f_malloc(sizeof(mxs_vector) * (m->numNorms + 1));
        r->normalOffset = (float *)f_malloc(sizeof(float) * (m->numNorms + 1));
        r->light = (float *)f_malloc(sizeof(float) * 3 * (m->numLights + 1));
        memset(r->world, 0, sizeof(mxs_vector) * (m->numPoints + 1));
        memset(r->normal, 0, sizeof(mxs_vector) * (m->numNorms + 1));
        memset(r->normalOffset, 0, sizeof(float) * (m->numNorms + 1));
        memset(r->light, 0, sizeof(float) * 3 * (m->numLights + 1));
        ObjectTrans(o, &t);
        TransformSubobj(r, &t, 0, 0);
        ChooseLights(r);
        ShadeObject(r);
        WorldBox(r, &t);
        FindCells(r);
        if (r->numCells == 0) {
            f_free(r->world);
            f_free(r->normal);
            f_free(r->normalOffset);
            f_free(r->light);
            continue;
        }
        polys += m->numPgons;
        cells += r->numCells;
        s_pCam = (sPortalPoint *)Grow(s_pCam, &s_nCamSize, m->numPoints, sizeof(sPortalPoint));
        s_pSide = (float *)Grow(s_pSide, &s_nSideSize, m->numNorms, sizeof(float));
        ++s_nObj;
    }
    ThiefLogAlways("rendobj: %d objects drawn, %d polygons, %d cell references, %d lights reach them, %d shadowed, "
                   "set up in %lu ms", s_nObj, polys, cells, s_nLit, s_nShadowed,
                   (unsigned long)(GetTickCount() - start));
}

int rendobj_count(void)
{
    return s_nObj;
}

const short *rendobj_cells(int i, int *count)
{
    *count = s_pObj[i].numCells;
    return s_pObj[i].cells;
}

float rendobj_distance2(int i)
{
    return Dist2(&s_pObj[i].obj->pos, &portal_camera_loc);
}

// One polygon (md_render_pgon_render_callback).
static void RenderPgon(const sRendObj *r, int index, const sPortalClip *clip)
{
    const sMdModel *m = r->model;
    const sMdPgon *p;
    sPortalModelVertex v[PORTAL_MAX_VERTS];
    grs_bitmap *texture = NULL;
    int colour = 0, k, prim;

    if (index < 0 || index >= m->numPgons)
        return;
    p = &m->pgons[index];
    if (p->norm >= m->numNorms || s_pSide[p->norm] + p->d <= 0 || p->num < 3 || p->num > PORTAL_MAX_VERTS)
        return;
    prim = p->type & MD_PGON_PRIM_MASK;
    if (prim == MD_PGON_PRIM_TMAP) {
        int mat = m->slotMat[p->data & 0xFF];

        texture = mat >= 0 ? m->mats[mat].texture : NULL;
        if (texture == NULL)
            return;
    } else if (prim == MD_PGON_PRIM_SOLID) {
        if ((p->type & MD_PGON_COLOR_MASK) == MD_PGON_COLOR_VCOL) {
            int mat = m->slotMat[p->data & 0xFF];

            colour = mat >= 0 ? ObjModelColour(m->mats[mat].ipal) : 0;
        } else {
            colour = p->data & 0xFF;
        }
    } else {
        return;
    }
    for (k = 0; k < p->num; ++k) {
        const sPortalPoint *c = &s_pCam[p->verts[k] < m->numPoints ? p->verts[k] : 0];

        v[k].x = c->x;
        v[k].y = c->y;
        v[k].z = c->z;
        v[k].i = 1.0f;
        if (p->type & MD_PGON_LIGHT_ON) {
            int l = p->verts[p->num + k];

            v[k].i = l < m->numLights ? r->light[l] : 1.0f;
        }
        v[k].u = v[k].v = 0;
        if (prim == MD_PGON_PRIM_TMAP) {
            int uv = p->verts[p->num * 2 + k];

            if (uv < m->numUvs) {
                v[k].u = m->uvs[uv * 2];
                v[k].v = m->uvs[uv * 2 + 1];
            }
        }
    }
    portal_draw_model_poly(p->num, v, texture, colour, clip);
}

static void RenderPgons(const sRendObj *r, ulong at, int count, const sPortalClip *clip)
{
    int i;

    for (i = 0; i < count; ++i) {
        ulong offset = ObjModelNodeU16(r->model, at + i * 2);

        if (offset < r->model->pgonBytes)
            RenderPgon(r, r->model->pgonAt[offset], clip);
    }
}

// render_node_b2f
static void RenderNode(const sRendObj *r, ulong n, const sPortalClip *clip, int depth)
{
    const sMdModel *m = r->model;
    int before, after;

    if (n >= m->nodeSize || depth > 64)
        return;
    switch (m->nodes[n]) {
    case MD_NODE_RAW:
        RenderPgons(r, n + 0x13, ObjModelNodeU16(m, n + 0x11), clip);
        break;
    case MD_NODE_SPLIT: {
        int norm = ObjModelNodeU16(m, n + 0x13);
        float side = (norm < m->numNorms ? s_pSide[norm] : 0) + ObjModelNodeFloat(m, n + 0x15);

        before = ObjModelNodeU16(m, n + 0x11);
        after = ObjModelNodeU16(m, n + 0x1D);
        RenderPgons(r, n + 0x1F, before, clip);
        if (side < 0) {
            RenderNode(r, ObjModelNodeU16(m, n + 0x1B), clip, depth + 1);
            RenderNode(r, ObjModelNodeU16(m, n + 0x19), clip, depth + 1);
        } else {
            RenderNode(r, ObjModelNodeU16(m, n + 0x19), clip, depth + 1);
            RenderNode(r, ObjModelNodeU16(m, n + 0x1B), clip, depth + 1);
        }
        RenderPgons(r, n + 0x1F + before * 2, after, clip);
        break;
    }
    case MD_NODE_CALL:
        before = ObjModelNodeU16(m, n + 0x11);
        after = ObjModelNodeU16(m, n + 0x15);
        RenderPgons(r, n + 0x17, before, clip);
        RenderNode(r, ObjModelNodeU16(m, n + 0x13), clip, depth + 1);
        RenderPgons(r, n + 0x17 + before * 2, after, clip);
        break;
    case MD_NODE_VCALL:
        break;
    case MD_NODE_SUBOBJ:
        // The points are already in their subobjects' spaces.
        RenderNode(r, n + 3, clip, depth + 1);
        break;
    }
}

static int CompareDepth(const void *a, const void *b)
{
    float x = ((const sSortPgon *)a)->depth, y = ((const sSortPgon *)b)->depth;

    return (y > x) - (y < x);
}

// mm's software pipeline: _mm_poly_transform, mm_polysort_global
// (0x0062C090: the visible triangles by depth, farthest first),
// mm_render_pgon_smatr_block (texture or colour material, lit per vertex).
static void RenderMesh(const sRendObj *r, const sPortalClip *clip)
{
    const sMmModel *m = r->mesh;
    int n = 0, i, k;

    for (k = 0; k < m->numVerts; ++k)
        portal_to_camera(&r->world[k], &s_pCam[k]);
    for (k = 0; k < m->numPgons; ++k) {
        const mxs_vector *nrm = &r->normal[k];
        const sMmPgon *p = &m->pgons[k];

        if (nrm->x * portal_camera_loc.x + nrm->y * portal_camera_loc.y + nrm->z * portal_camera_loc.z -
                r->normalOffset[k] <= 0)
            continue;
        s_pSort[n].depth = s_pCam[p->v[0]].z + s_pCam[p->v[1]].z + s_pCam[p->v[2]].z;
        s_pSort[n].index = k;
        ++n;
    }
    qsort(s_pSort, n, sizeof(s_pSort[0]), CompareDepth);
    for (i = 0; i < n; ++i) {
        const sMmPgon *p = &m->pgons[s_pSort[i].index];
        const sMmMat *mat = &m->mats[p->mat < m->numMats ? p->mat : 0];
        sPortalModelVertex v[3];
        grs_bitmap *texture = NULL;
        int colour = 0;

        if (mat->type == 0) {
            if ((texture = mat->texture) == NULL)
                continue;
        } else {
            colour = ObjModelColour(mat->ipal);
        }
        for (k = 0; k < 3; ++k) {
            const sPortalPoint *c = &s_pCam[p->v[k]];

            v[k].x = c->x;
            v[k].y = c->y;
            v[k].z = c->z;
            v[k].i = r->light[p->v[k]];
            v[k].u = m->uvns[p->v[k]].u;
            v[k].v = m->uvns[p->v[k]].v;
        }
        portal_draw_model_poly(3, v, texture, colour, clip);
    }
}

// The creatures' motions at sim time ms: a creature that is drawn is posed
// again when its frame is stale (its lights stay those of its position).
void rendobj_update(unsigned long ms)
{
    int i;

    if (!StandInAnimateCreatures(ms))
        return;
    ++s_nStamp;
    // A creature that starts a motion may have walked or turned: its box
    // as posed now, widened by how far the new motion moves it and by its
    // radius (the limbs swing out), and the cells that box reaches.
    for (i = 0; i < s_nObj; ++i) {
        sRendObj *r = &s_pObj[i];
        const sStandInCreature *c;
        sTrans t;
        float grow;

        if (!r->animated || (c = StandInCreature(r->obj->obj)) == NULL || c->moves == r->moves)
            continue;
        r->moves = c->moves;
        ObjectTrans(r->obj, &t);
        TransformMesh(r, &t);
        ShadeObject(r);
        r->stamp = s_nStamp;
        WorldBox(r, &t);
        grow = c->reach + r->radius * 0.5f;
        r->bmin.x -= grow;
        r->bmin.y -= grow;
        r->bmax.x += grow;
        r->bmax.y += grow;
        FindCells(r);
    }
}

void rendobj_render(int i, const sPortalClip *clip)
{
    sRendObj *r = &s_pObj[i];
    const sMdModel *m = r->model;
    int k;

    if (r->mesh) {
        if (r->animated && r->stamp != s_nStamp) {
            sTrans t;

            ObjectTrans(r->obj, &t);
            TransformMesh(r, &t);
            ShadeObject(r);
            r->stamp = s_nStamp;
        }
        ++portal_stats.objects;
        RenderMesh(r, clip);
        return;
    }

    for (k = 0; k < m->numPoints; ++k)
        portal_to_camera(&r->world[k], &s_pCam[k]);
    // md_set_globals' buff_norms: each normal's side of the camera.
    for (k = 0; k < m->numNorms; ++k)
        s_pSide[k] = r->normal[k].x * portal_camera_loc.x + r->normal[k].y * portal_camera_loc.y +
                     r->normal[k].z * portal_camera_loc.z - r->normalOffset[k];
    ++portal_stats.objects;
    RenderNode(r, 0, clip, 0);
}
