// Thief PPC: the polygons of a cell (see portal.h).
//
// draw_region (portdraw.c, Dromed.exe 0x0054D360) draws the cell's render
// polygons that face the camera (check_surface_visible 0x0054CB80), each
// clipped to the view (r3_clip_polygon) and to the cell's region
// (portclip_clip_polygon 0x00553E40). draw_surface picks the mip level
// (compute_mip 0x0054CFB0: distance and foreshortening against
// texture_mag, portal_detail_level 1.9, dot_clamp 0.6), the lit surface
// (portsurf.cpp) or the raw texture, and the texture mapping
// (compute_tmapping: the anchor vertex moved back by u_base/v_base in
// 1/4096 and, for a lit surface, forward to the lightmap's base_u/base_v
// in 1/4; one u unit is 64 >> mip texels; g2pt_calc_uvw_deltas
// 0x005E2350 turns it into the screen gradients of u, v and 1/z). A
// polygon without a texture (the sky, texture ids from 249) is the
// background hack (portbg.c render_background_hack 0x00554260); here the
// sky box faces of the FAMILY chunk's sky are drawn into it. The mapper
// is the port's own C (perspective divide every 16 pixels, like the
// original's subdivision), not the original's assembler.
//
// The cell's clut (g2pt_clut): a cell of a hazing medium (water) is seen
// through its haze clut plus compute_water_clut after the chain it was
// reached by (portal.cpp), other cells through that chain alone; the
// polygons and the cell's objects are drawn through it (portsurf.cpp
// turns it into 16-bit tables). A transparent texture (BMF_TRANS, the
// water surfaces) leaves its index 0 texels out and ignores the clut
// (ptmap_transp).

#include "portal_.h"

#include <math.h>

#include "porthw.h"
#include "portwatr.h"
#include "texmem.h"

#define NEAR_Z PORTAL_NEAR_Z
#define SPAN 16

static float s_fPremul, s_fPremul2, s_fDotClamp2;
static const float s_fDetail = 1.90f, s_fDotClamp = 0.6f;

// portal_mip_setup (zoom 1).
void portal_mip_setup(void)
{
    double pixelScale = portal_width * (1.0 / 128.0);

    s_fDotClamp2 = s_fDotClamp * s_fDotClamp;
    s_fPremul = (float)(pixelScale * s_fDetail);
    s_fPremul2 = (float)(pixelScale * pixelScale * s_fDetail * s_fDetail * s_fDotClamp2);
}

static int ComputeMip(const PortalPolyRender *render, const PortalPlane *plane)
{
    double dist, k, sz;
    mxs_vector eye;

    eye.x = portal_camera_loc.x - render->center.x;
    eye.y = portal_camera_loc.y - render->center.y;
    eye.z = portal_camera_loc.z - render->center.z;
    dist = sqrt(eye.x * eye.x + eye.y * eye.y + eye.z * eye.z);
    if (dist <= 0)
        return 0;
    k = eye.x * plane->normal.x + eye.y * plane->normal.y + eye.z * plane->normal.z;
    dist = dist - render->texture_mag * 2 * (1 - k / dist);
    if (dist <= 0)
        return 0;
    k /= dist;
    if (k > 1.0)
        k = 1.0;
    if (k < s_fDotClamp)
        k = s_fDotClamp;
    sz = k * (s_fPremul * render->texture_mag / dist);
    if (sz >= 1.0)
        return 0;
    if (sz >= 0.5)
        return 1;
    if (sz >= 0.25)
        return 2;
    return sz >= 0.125 ? 3 : 4;
}

int portal_compute_mip(const PortalPolyRender *render, const PortalPlane *plane)
{
    return ComputeMip(render, plane);
}

static void Project(sPortalPoint *p)
{
    float iz = portal_focal / p->z;

    p->sx = portal_cx + p->x * iz;
    p->sy = portal_cy + p->y * iz;
}

int portal_clip_near(int n, const sPortalPoint *in, sPortalPoint *out)
{
    int i, m = 0;

    for (i = 0; i < n; ++i) {
        const sPortalPoint *a = &in[i], *b = &in[(i + 1) % n];

        if (a->z >= NEAR_Z)
            out[m++] = *a;
        if ((a->z >= NEAR_Z) != (b->z >= NEAR_Z)) {
            float t = (NEAR_Z - a->z) / (b->z - a->z);

            out[m].x = a->x + (b->x - a->x) * t;
            out[m].y = a->y + (b->y - a->y) * t;
            out[m].z = NEAR_Z;
            ++m;
        }
    }
    for (i = 0; i < m; ++i)
        Project(&out[i]);
    return m;
}

// Screen polygons: x, y only.
struct sScreenPoly {
    int n;
    float x[PORTAL_MAX_VERTS + 16], y[PORTAL_MAX_VERTS + 16];
};

// Keep the part where a*x + b*y + c >= 0.
static void ClipHalf(sScreenPoly *p, float a, float b, float c)
{
    float x[PORTAL_MAX_VERTS + 16], y[PORTAL_MAX_VERTS + 16], d0, d1;
    int i, m = 0, n = p->n;

    if (n < 3)
        return;
    for (i = 0; i < n; ++i) {
        int j = i + 1 == n ? 0 : i + 1;

        d0 = a * p->x[i] + b * p->y[i] + c;
        d1 = a * p->x[j] + b * p->y[j] + c;
        if (d0 >= 0 && m < PORTAL_MAX_VERTS + 15) {
            x[m] = p->x[i];
            y[m++] = p->y[i];
        }
        if ((d0 >= 0) != (d1 >= 0) && m < PORTAL_MAX_VERTS + 15) {
            float t = d0 / (d0 - d1);

            x[m] = p->x[i] + (p->x[j] - p->x[i]) * t;
            y[m++] = p->y[i] + (p->y[j] - p->y[i]) * t;
        }
    }
    for (i = 0; i < m; ++i) {
        p->x[i] = x[i];
        p->y[i] = y[i];
    }
    p->n = m;
}

// portclip_clip_polygon: the octagon's eight sides.
static void ClipOctagon(sScreenPoly *p, const sPortalClip *c)
{
    ClipHalf(p, 1, 0, -c->lo[0]);
    ClipHalf(p, -1, 0, c->hi[0]);
    ClipHalf(p, 0, 1, -c->lo[1]);
    ClipHalf(p, 0, -1, c->hi[1]);
    ClipHalf(p, 1, 1, -c->lo[2]);
    ClipHalf(p, -1, -1, c->hi[2]);
    ClipHalf(p, 1, -1, -c->lo[3]);
    ClipHalf(p, -1, 1, c->hi[3]);
}

// The screen gradients of a mapping (g2pt_tmap_data): s = (su.x*X +
// su.y*Y + su.z) / (w.x*X + w.y*Y + w.z) at pixel centre (X, Y), t alike.
struct sMapping {
    mxs_vector su, sv, w;
};

static void Gradient(const mxs_vector *k, mxs_vector *g)
{
    g->x = k->x / portal_focal;
    g->y = k->y / portal_focal;
    g->z = k->z - g->x * portal_cx - g->y * portal_cy;
}

static void Cross(const mxs_vector *a, const mxs_vector *b, mxs_vector *c)
{
    c->x = a->y * b->z - a->z * b->y;
    c->y = a->z * b->x - a->x * b->z;
    c->z = a->x * b->y - a->y * b->x;
}

// The point p + u*U + v*V (camera space) at texel (u*scaleU, v*scaleV).
static void SetupMapping(const mxs_vector *p, const mxs_vector *u, const mxs_vector *v, float scaleU, float scaleV,
                         sMapping *m)
{
    mxs_vector a, b, c;

    Cross(v, p, &a);
    Cross(p, u, &b);
    Cross(u, v, &c);
    a.x *= scaleU;
    a.y *= scaleU;
    a.z *= scaleU;
    b.x *= scaleV;
    b.y *= scaleV;
    b.z *= scaleV;
    Gradient(&a, &m->su);
    Gradient(&b, &m->sv);
    Gradient(&c, &m->w);
}

// The source of a polygon's texels.
struct sSource {
    const ushort *surface;      // lit surface (clamped), or
    const uchar *texture;       // raw texture (wrapped) through
    const ushort *clut;         // a light table row
    int w, h, wlog;
    int trans;                  // texel 0 is transparent
};

static short s_aLeft[1024], s_aRight[1024];

static inline int ToFix(float f)
{
    return (int)(f * 65536.0f);
}

static void DrawSpan(ushort *to, int count, float fx, float fy, const sMapping *m, const sSource *src)
{
    float U = m->su.x * fx + m->su.y * fy + m->su.z;
    float V = m->sv.x * fx + m->sv.y * fy + m->sv.z;
    float W = m->w.x * fx + m->w.y * fy + m->w.z;
    float iw = 1.0f / W, s0 = U * iw, t0 = V * iw;
    int smax = (src->w << 16) - 1, tmax = (src->h << 16) - 1;

    while (count > 0) {
        int len = count < SPAN ? count : SPAN, s, t, ds, dt, i;
        float s1, t1;

        U += m->su.x * len;
        V += m->sv.x * len;
        W += m->w.x * len;
        iw = 1.0f / W;
        s1 = U * iw;
        t1 = V * iw;
        s = ToFix(s0);
        t = ToFix(t0);
        ds = ToFix(s1);
        dt = ToFix(t1);
        if (src->surface) {
            const ushort *bits = src->surface;
            int w = src->w;

            // Clamp the ends: everything between stays inside.
            if (s < 0) s = 0; else if (s > smax) s = smax;
            if (t < 0) t = 0; else if (t > tmax) t = tmax;
            if (ds < 0) ds = 0; else if (ds > smax) ds = smax;
            if (dt < 0) dt = 0; else if (dt > tmax) dt = tmax;
            ds = (ds - s) / len;
            dt = (dt - t) / len;
            for (i = 0; i < len; ++i) {
                to[i] = bits[(t >> 16) * w + (s >> 16)];
                s += ds;
                t += dt;
            }
        } else {
            const uchar *bits = src->texture;
            const ushort *clut = src->clut;
            int wmask = src->w - 1, hmask = src->h - 1, wlog = src->wlog;

            ds = (ds - s) / len;
            dt = (dt - t) / len;
            if (src->trans) {
                for (i = 0; i < len; ++i) {
                    uchar c = bits[(((t >> 16) & hmask) << wlog) + ((s >> 16) & wmask)];

                    if (c)
                        to[i] = clut[c];
                    s += ds;
                    t += dt;
                }
            } else {
                for (i = 0; i < len; ++i) {
                    to[i] = clut[bits[(((t >> 16) & hmask) << wlog) + ((s >> 16) & wmask)]];
                    s += ds;
                    t += dt;
                }
            }
        }
        to += len;
        count -= len;
        s0 = s1;
        t0 = t1;
    }
}

// Scan conversion of a convex screen polygon (pixel centres inside):
// s_aLeft/s_aRight of the rows [*ymin, *ymax); FALSE when empty.
static int ScanPoly(const sScreenPoly *p, int *pymin, int *pymax)
{
    int i, y, y0, y1, ymin, ymax;
    float top = p->y[0], bottom = p->y[0];

    if (p->n < 3)
        return FALSE;
    for (i = 1; i < p->n; ++i) {
        if (p->y[i] < top)
            top = p->y[i];
        if (p->y[i] > bottom)
            bottom = p->y[i];
    }
    ymin = (int)ceil(top - 0.5f);
    ymax = (int)ceil(bottom - 0.5f);
    if (ymin < 0)
        ymin = 0;
    if (ymax > portal_height)
        ymax = portal_height;
    if (ymin >= ymax)
        return FALSE;
    for (y = ymin; y < ymax; ++y) {
        s_aLeft[y] = 32767;
        s_aRight[y] = -32768;
    }
    for (i = 0; i < p->n; ++i) {
        int j = i + 1 == p->n ? 0 : i + 1;
        float xa = p->x[i], ya = p->y[i], xb = p->x[j], yb = p->y[j], dxdy, x;

        if (ya > yb) {
            float tx = xa, ty = ya;

            xa = xb;
            ya = yb;
            xb = tx;
            yb = ty;
        }
        y0 = (int)ceil(ya - 0.5f);
        y1 = (int)ceil(yb - 0.5f);
        if (y0 < ymin)
            y0 = ymin;
        if (y1 > ymax)
            y1 = ymax;
        if (y0 >= y1)
            continue;
        dxdy = (xb - xa) / (yb - ya);
        x = xa + (y0 + 0.5f - ya) * dxdy;
        for (y = y0; y < y1; ++y, x += dxdy) {
            int xi = (int)ceil(x - 0.5f);

            if (xi < 0)
                xi = 0;
            if (xi > portal_width)
                xi = portal_width;
            if (xi < s_aLeft[y])
                s_aLeft[y] = (short)xi;
            if (xi > s_aRight[y])
                s_aRight[y] = (short)xi;
        }
    }
    *pymin = ymin;
    *pymax = ymax;
    return TRUE;
}

static void DrawPoly(const sScreenPoly *p, const sMapping *m, const sSource *src)
{
    int y, ymin, ymax;

    if (!ScanPoly(p, &ymin, &ymax))
        return;
    for (y = ymin; y < ymax; ++y)
        if (s_aRight[y] > s_aLeft[y])
            DrawSpan(portal_screen + y * portal_screen_row + s_aLeft[y], s_aRight[y] - s_aLeft[y],
                     s_aLeft[y] + 0.5f, y + 0.5f, m, src);
}

// Model polygons (rendobj.cpp). The original draws them through r3d and
// the g2 lit mappers: Gouraud light linear on the screen, light row =
// i * grd_light_table_size (16; tmsetup.c i_scale), 16-bit through the
// palette's light table. Here the light is a plane over the screen (from
// the polygon's largest fan triangle) and the texture mapping comes from
// three vertices' uv in camera space, perspective correct like the
// terrain's.

// Near-plane clip keeping the light.
static int ClipNearLit(int n, const sPortalModelVertex *in, sPortalModelVertex *out)
{
    int i, m = 0;

    for (i = 0; i < n; ++i) {
        const sPortalModelVertex *a = &in[i], *b = &in[(i + 1) % n];

        if (a->z >= NEAR_Z)
            out[m++] = *a;
        if ((a->z >= NEAR_Z) != (b->z >= NEAR_Z)) {
            float t = (NEAR_Z - a->z) / (b->z - a->z);

            out[m].x = a->x + (b->x - a->x) * t;
            out[m].y = a->y + (b->y - a->y) * t;
            out[m].z = NEAR_Z;
            out[m].i = a->i + (b->i - a->i) * t;
            out[m].u = out[m].v = 0;
            ++m;
        }
    }
    return m;
}

static void DrawModelSpan(ushort *to, int count, float fx, float fy, const sMapping *m, const grs_bitmap *tex,
                          const ushort (*ltab)[256], int colour, int light, int dlight)
{
    if (tex == NULL) {
        int i;

        for (i = 0; i < count; ++i, light += dlight)
            to[i] = ltab[light >> 16][colour];
        return;
    }
    {
        float U = m->su.x * fx + m->su.y * fy + m->su.z;
        float V = m->sv.x * fx + m->sv.y * fy + m->sv.z;
        float W = m->w.x * fx + m->w.y * fy + m->w.z;
        float iw = 1.0f / W, s0 = U * iw, t0 = V * iw;
        const uchar *bits = tex->bits;
        int wmask = tex->w - 1, hmask = tex->h - 1, wlog = tex->wlog;

        while (count > 0) {
            int len = count < SPAN ? count : SPAN, s, t, ds, dt, i;
            float s1, t1;

            U += m->su.x * len;
            V += m->sv.x * len;
            W += m->w.x * len;
            iw = 1.0f / W;
            s1 = U * iw;
            t1 = V * iw;
            s = ToFix(s0);
            t = ToFix(t0);
            ds = (ToFix(s1) - s) / len;
            dt = (ToFix(t1) - t) / len;
            for (i = 0; i < len; ++i) {
                to[i] = ltab[light >> 16][bits[(((t >> 16) & hmask) << wlog) + ((s >> 16) & wmask)]];
                s += ds;
                t += dt;
                light += dlight;
            }
            to += len;
            count -= len;
            s0 = s1;
            t0 = t1;
        }
    }
}

static inline int LightFix(float i)
{
    // Rows 0..15 in 16.16, kept just below row 16.
    int l = (int)(i * (16.0f * 65536.0f));

    return l < 0 ? 0 : l > 0xFFFFF ? 0xFFFFF : l;
}

void portal_draw_model_poly(int n, const sPortalModelVertex *v, grs_bitmap *texture, int colour,
                            const sPortalClip *clip)
{
    sPortalModelVertex out[PORTAL_MAX_VERTS + 8];
    sScreenPoly sp;
    sMapping m;
    const grs_bitmap *tex = NULL;
    float sx[PORTAL_MAX_VERTS + 8], sy[PORTAL_MAX_VERTS + 8], best = 0, didx = 0, didy = 0, i0, x0, y0;
    int k, c, y, ymin, ymax, slot = TexmemGameSlot();

    if (g_lgd3d) {
        portal_draw_model_poly_lgd3d(n, v, texture, colour, clip);
        return;
    }
    if (slot < 0)
        return;
    if (texture) {
        // The vertex pair with the largest uv parallelogram against v[0].
        mxs_vector e1, e2, U, V, P;
        float det = 0, du1 = 0, dv1 = 0, du2 = 0, dv2 = 0, zmin = 1e30f, tpp, lu, lv;
        int a = -1, b = -1, mip = 0;

        for (k = 1; k + 1 < n; ++k) {
            float d1u = v[k].u - v[0].u, d1v = v[k].v - v[0].v, d2u = v[k + 1].u - v[0].u, d2v = v[k + 1].v - v[0].v;
            float d = d1u * d2v - d2u * d1v;

            if (fabsf(d) > fabsf(det)) {
                det = d;
                a = k;
                b = k + 1;
                du1 = d1u;
                dv1 = d1v;
                du2 = d2u;
                dv2 = d2v;
            }
        }
        if (a < 0 || fabsf(det) < 1e-8f)
            return;
        e1.x = v[a].x - v[0].x;
        e1.y = v[a].y - v[0].y;
        e1.z = v[a].z - v[0].z;
        e2.x = v[b].x - v[0].x;
        e2.y = v[b].y - v[0].y;
        e2.z = v[b].z - v[0].z;
        U.x = (dv2 * e1.x - dv1 * e2.x) / det;
        U.y = (dv2 * e1.y - dv1 * e2.y) / det;
        U.z = (dv2 * e1.z - dv1 * e2.z) / det;
        V.x = (du1 * e2.x - du2 * e1.x) / det;
        V.y = (du1 * e2.y - du2 * e1.y) / det;
        V.z = (du1 * e2.z - du2 * e1.z) / det;
        P.x = v[0].x - v[0].u * U.x - v[0].v * V.x;
        P.y = v[0].y - v[0].u * U.y - v[0].v * V.y;
        P.z = v[0].z - v[0].u * U.z - v[0].v * V.z;
        // Mip level: texels per pixel at the nearest vertex.
        for (k = 0; k < n; ++k)
            if (v[k].z < zmin)
                zmin = v[k].z;
        if (zmin < NEAR_Z)
            zmin = NEAR_Z;
        lu = sqrtf(U.x * U.x + U.y * U.y + U.z * U.z);
        lv = sqrtf(V.x * V.x + V.y * V.y + V.z * V.z);
        tpp = zmin / portal_focal * (lu > 0 ? texture->w / lu : 0);
        if (lv > 0 && zmin / portal_focal * texture->h / lv > tpp)
            tpp = zmin / portal_focal * texture->h / lv;
        while (tpp >= 2.0f && mip + 1 < TEXMEM_MAX_MIPS && texture[mip + 1].w != 0) {
            tpp *= 0.5f;
            ++mip;
        }
        tex = &texture[mip];
        SetupMapping(&P, &U, &V, (float)tex->w, (float)tex->h, &m);
    }
    n = ClipNearLit(n, v, out);
    if (n < 3)
        return;
    for (k = 0; k < n; ++k) {
        float iz = portal_focal / out[k].z;

        sx[k] = portal_cx + out[k].x * iz;
        sy[k] = portal_cy + out[k].y * iz;
    }
    // The light plane from the fan triangle with the largest area.
    i0 = out[0].i;
    x0 = sx[0];
    y0 = sy[0];
    for (k = 1; k + 1 < n; ++k) {
        float ax = sx[k] - x0, ay = sy[k] - y0, bx = sx[k + 1] - x0, by = sy[k + 1] - y0;
        float area = ax * by - bx * ay;

        if (fabsf(area) > fabsf(best)) {
            float di1 = out[k].i - i0, di2 = out[k + 1].i - i0;

            best = area;
            didx = (di1 * by - di2 * ay) / area;
            didy = (di2 * ax - di1 * bx) / area;
        }
    }
    if (fabsf(best) < 0.01f)
        return;
    sp.n = n;
    for (k = 0; k < n; ++k) {
        sp.x[k] = sx[k];
        sp.y[k] = sy[k];
    }
    ClipOctagon(&sp, clip);
    if (!ScanPoly(&sp, &ymin, &ymax))
        return;
    ++portal_stats.polys;
    for (y = ymin; y < ymax; ++y) {
        int count = s_aRight[y] - s_aLeft[y], light, end;
        float fx = s_aLeft[y] + 0.5f, fy = y + 0.5f, il;

        if (count <= 0)
            continue;
        il = i0 + (fx - x0) * didx + (fy - y0) * didy;
        light = LightFix(il);
        end = LightFix(il + didx * (count - 1));
        c = count > 1 ? (end - light) / (count - 1) : 0;
        DrawModelSpan(portal_screen + y * portal_screen_row + s_aLeft[y], count, fx, fy, &m, tex,
                      portal_cur_clut ? portal_cur_clut->ltab : portal_ltab, colour, light, c);
    }
}

// The background hack (portbg.c): a cube around the camera whose six
// faces are drawn into the sky polygon like a cell's polygons
// (background_cube: texture ids 250-255, the sky's t, b, e, n, w, s
// faces of family_load_sky; east is +y, north -x; one u unit spans the
// face, in texels of the face's width, clamped like portal_clip_num's
// mapping).
static const signed char s_aCubeVertex[8][3] = {
    { 1, 1, 1 }, { -1, 1, 1 }, { -1, -1, 1 }, { 1, -1, 1 },
    { 1, 1, -1 }, { -1, 1, -1 }, { -1, -1, -1 }, { 1, -1, -1 },
};

struct sCubeFace {
    uchar face;                 // texmem.h SKY_xxx
    uchar vertex[4];            // the first is the anchor
    signed char u[3], v[3];     // tex_u, tex_v (in face sizes)
    uchar base;                 // u_base and v_base of one unit
};

static const sCubeFace s_aCubeFace[6] = {
    { SKY_TOP, { 0, 1, 2, 3 }, { 1, 0, 0 }, { 0, 1, 0 }, 1 },
    { SKY_BOTTOM, { 7, 6, 5, 4 }, { 1, 0, 0 }, { 0, -1, 0 }, 0 },
    { SKY_EAST, { 1, 0, 4, 5 }, { 1, 0, 0 }, { 0, 0, -1 }, 0 },
    { SKY_NORTH, { 2, 1, 5, 6 }, { 0, 1, 0 }, { 0, 0, -1 }, 0 },
    { SKY_WEST, { 3, 2, 6, 7 }, { -1, 0, 0 }, { 0, 0, -1 }, 0 },
    { SKY_SOUTH, { 0, 3, 7, 4 }, { 0, -1, 0 }, { 0, 0, -1 }, 0 },
};

int portal_sky_face(int f, grs_bitmap **texture, mxs_vector corners[4], mxs_vector *origin, mxs_vector *u,
                    mxs_vector *v)
{
    const sCubeFace *face = &s_aCubeFace[f];
    int k;

    *texture = TexmemSky(face->face);
    if (*texture == NULL)
        return FALSE;
    for (k = 0; k < 4; ++k) {
        corners[k].x = s_aCubeVertex[face->vertex[k]][0];
        corners[k].y = s_aCubeVertex[face->vertex[k]][1];
        corners[k].z = s_aCubeVertex[face->vertex[k]][2];
    }
    u->x = 2.0f * face->u[0];
    u->y = 2.0f * face->u[1];
    u->z = 2.0f * face->u[2];
    v->x = 2.0f * face->v[0];
    v->y = 2.0f * face->v[1];
    v->z = 2.0f * face->v[2];
    origin->x = corners[0].x - (u->x + v->x) * face->base;
    origin->y = corners[0].y - (u->y + v->y) * face->base;
    origin->z = corners[0].z - (u->z + v->z) * face->base;
    return TRUE;
}

static void DrawSky(const sScreenPoly *poly)
{
    float area = 0;
    int f, i, k;

    for (i = 0; i < poly->n; ++i) {
        int j = i + 1 == poly->n ? 0 : i + 1;

        area += poly->x[i] * poly->y[j] - poly->x[j] * poly->y[i];
    }
    for (f = 0; f < 6; ++f) {
        const sCubeFace *face = &s_aCubeFace[f];
        grs_bitmap *tex = TexmemSky(face->face);
        mxs_vector corner, u, v, pc, uc, vc;
        sPortalPoint in[4], out[8];
        sScreenPoly sp;
        sMapping m;
        sSource src;
        int n;

        if (tex == NULL)
            continue;
        for (k = 0; k < 4; ++k) {
            mxs_vector cc;

            corner.x = s_aCubeVertex[face->vertex[k]][0];
            corner.y = s_aCubeVertex[face->vertex[k]][1];
            corner.z = s_aCubeVertex[face->vertex[k]][2];
            portal_dir_to_camera(&corner, &cc);
            in[k].x = cc.x;
            in[k].y = cc.y;
            in[k].z = cc.z;
        }
        n = portal_clip_near(4, in, out);
        if (n < 3)
            continue;
        sp.n = n;
        for (k = 0; k < n; ++k) {
            sp.x[k] = out[k].sx;
            sp.y[k] = out[k].sy;
        }
        // Inside the sky polygon: its edges as half-planes. The region
        // clip leaves vertices that differ only by rounding; such an edge
        // has no direction and would cut the face anywhere.
        for (i = 0; i < poly->n && sp.n >= 3; ++i) {
            int j = i + 1 == poly->n ? 0 : i + 1;
            float ex = poly->x[j] - poly->x[i], ey = poly->y[j] - poly->y[i];
            float a = area > 0 ? -ey : ey, b = area > 0 ? ex : -ex;

            if (ex * ex + ey * ey < 1e-4f)
                continue;
            ClipHalf(&sp, a, b, -(a * poly->x[i] + b * poly->y[i]));
        }
        if (sp.n < 3)
            continue;
        u.x = 2.0f * face->u[0];
        u.y = 2.0f * face->u[1];
        u.z = 2.0f * face->u[2];
        v.x = 2.0f * face->v[0];
        v.y = 2.0f * face->v[1];
        v.z = 2.0f * face->v[2];
        corner.x = s_aCubeVertex[face->vertex[0]][0] - (u.x + v.x) * face->base;
        corner.y = s_aCubeVertex[face->vertex[0]][1] - (u.y + v.y) * face->base;
        corner.z = s_aCubeVertex[face->vertex[0]][2] - (u.z + v.z) * face->base;
        portal_dir_to_camera(&corner, &pc);
        portal_dir_to_camera(&u, &uc);
        portal_dir_to_camera(&v, &vc);
        SetupMapping(&pc, &uc, &vc, (float)tex->w, (float)tex->h, &m);
        // Unlit: the palette.
        src.surface = NULL;
        src.texture = tex->bits;
        src.clut = portal_unlit;
        src.trans = FALSE;
        src.w = tex->w;
        src.h = tex->h;
        src.wlog = tex->wlog;
        DrawPoly(&sp, &m, &src);
    }
}

PortalCellMotion portal_cell_motion[MAX_CELL_MOTION];  // Dromed.exe 0x00F70B80

// A hacked system for mapping distance in water to a clut id: 1.37 always
// takes the entry for a middling distance (64 >> 3).
static const uchar water_clut[32] = {   // Dromed.exe 0x006EC240
    0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 5, 6, 6, 6, 7, 7, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10, 10, 11, 11, 11
};

// Dromed.exe 0x0054D260
int compute_water_clut(void)
{
    return water_clut[64 >> 3];
}

void draw_region(int cell, const sPortalPoint *points, const sPortalClip *clip, ClutChain *chain)
{
    PortalCell *r = wr_cell[cell];
    sPortalPoint in[PORTAL_MAX_VERTS], out[PORTAL_MAX_VERTS + 8];
    int i, k, n, voff = 0;
    ulong changed = r->changed_anim_light_bitmask;
    const uchar *clut = NULL;

    portal_cur_anim_light_index_list = r->anim_light_index_list;
    if (r->medium == 255) {
        clut = pt_clut_list[255];
    } else {
        uchar haze = r->motion_index ? pt_motion_haze_clut[r->motion_index] : 0;

        if (!haze)
            haze = pt_medium_haze_clut[r->medium];
        if (haze) {
            ClutChain temp;

            temp.clut_id = (uchar)(haze + compute_water_clut());
            temp.clut_id2 = 0;
            temp.next = chain->clut_id ? chain : NULL;
            clut = pt_get_clut(&temp);
        } else if (chain->clut_id) {
            clut = pt_get_clut(chain);
        }
    }
    portal_set_clut(clut);
    for (i = 0; i < r->num_render_polys; voff += r->poly_list[i].num_vertices, ++i) {
        PortalPolygon *poly = &r->poly_list[i];
        PortalPolyRender *render = &r->render_list[i];
        PortalLightMap *lt = r->light_list ? &r->light_list[i] : NULL;
        PortalPlane *plane = &r->plane_list[poly->planeid];
        grs_bitmap *texture;
        sPortalSurface *surface = NULL;
        sScreenPoly sp;
        sMapping m;
        sSource src;
        mxs_vector u, v, anchor, uc, vc;
        sPortalPoint pc;
        float usc, vsc, sc;
        int mip, notLight;

        // Surfaces of animated lights that changed are rebuilt, facing
        // the camera or not.
        if (lt && (lt->anim_light_bitmask & changed))
            uncache_surface(render);
        if (PortalDistPointFromPlane(plane, &portal_camera_loc) <= 0)
            continue;
        if (poly->num_vertices > PORTAL_MAX_VERTS)
            continue;
        for (k = 0; k < poly->num_vertices; ++k)
            in[k] = points[r->vertex_list[voff + k]];
        n = portal_clip_near(poly->num_vertices, in, out);
        if (n < 3)
            continue;
        sp.n = n;
        for (k = 0; k < n; ++k) {
            sp.x[k] = out[k].sx;
            sp.y[k] = out[k].sy;
        }
        ClipOctagon(&sp, clip);
        if (sp.n < 3)
            continue;
        ++portal_stats.polys;
        texture = render->texture_id < BACKHACK_IDX ? TexmemGet(render->texture_id) : NULL;
        if (texture == NULL) {
            DrawSky(&sp);
            continue;
        }
        mip = ComputeMip(render, plane);
        while (mip > 0 && texture[mip].w == 0)
            --mip;
        notLight = lt == NULL || (poly->flags & RENDER_DOESNT_LIGHT);
        if (!notLight)
            surface = get_cached_surface(render, lt, &texture[mip], mip);
        if (poly->motion_index && portal_cell_motion[poly->motion_index].in_motion) {
            // A moving water surface (portwatr.cpp).
            portal_position_portal_texture(&uc, &vc, &anchor, render, plane,
                                           &portal_cell_motion[poly->motion_index]);
        } else {
            // compute_tmapping
            usc = render->u_base * (1.0f / (16.0f * 256.0f));
            vsc = render->v_base * (1.0f / (16.0f * 256.0f));
            if (surface) {
                usc -= lt->base_u * 0.25f;
                vsc -= lt->base_v * 0.25f;
            }
            u = render->tex_u;
            v = render->tex_v;
            anchor = r->vpool[r->vertex_list[voff + render->texture_anchor]];
            anchor.x -= u.x * usc + v.x * vsc;
            anchor.y -= u.y * usc + v.y * vsc;
            anchor.z -= u.z * usc + v.z * vsc;
            portal_to_camera(&anchor, &pc);
            portal_dir_to_camera(&u, &uc);
            portal_dir_to_camera(&v, &vc);
            anchor.x = pc.x;
            anchor.y = pc.y;
            anchor.z = pc.z;
        }
        sc = (float)(64 >> mip);
        SetupMapping(&anchor, &uc, &vc, sc, sc, &m);
        if (surface) {
            src.surface = surface->bits;
            src.texture = NULL;
            src.clut = NULL;
            src.trans = FALSE;
            src.w = surface->w;
            src.h = surface->h;
            src.wlog = 0;
        } else {
            src.surface = NULL;
            src.texture = texture[mip].bits;
            src.trans = texture[mip].flags & BMF_TRANS;
            // The transparent mapper has no clut (g2pt pt_main.c
            // 0x005E0070 chains none).
            src.clut = portal_cur_clut && !src.trans ? portal_cur_clut->unlit : portal_unlit;
            src.w = texture[mip].w;
            src.h = texture[mip].h;
            src.wlog = texture[mip].wlog;
        }
        DrawPoly(&sp, &m, &src);
    }
    r->changed_anim_light_bitmask = 0;
}
