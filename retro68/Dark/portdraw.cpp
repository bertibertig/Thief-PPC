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

#include "portal_.h"

#include <math.h>

#include "texmem.h"

#define NEAR_Z 0.1f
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
            for (i = 0; i < len; ++i) {
                to[i] = clut[bits[(((t >> 16) & hmask) << wlog) + ((s >> 16) & wmask)]];
                s += ds;
                t += dt;
            }
        }
        to += len;
        count -= len;
        s0 = s1;
        t0 = t1;
    }
}

// Scan conversion of a convex screen polygon (pixel centres inside).
static void DrawPoly(const sScreenPoly *p, const sMapping *m, const sSource *src)
{
    int i, y, y0, y1, ymin, ymax;
    float top = p->y[0], bottom = p->y[0];

    if (p->n < 3)
        return;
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
        return;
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
    for (y = ymin; y < ymax; ++y)
        if (s_aRight[y] > s_aLeft[y])
            DrawSpan(portal_screen + y * portal_screen_row + s_aLeft[y], s_aRight[y] - s_aLeft[y],
                     s_aLeft[y] + 0.5f, y + 0.5f, m, src);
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
        // Inside the sky polygon: its edges as half-planes.
        for (i = 0; i < poly->n && sp.n >= 3; ++i) {
            int j = i + 1 == poly->n ? 0 : i + 1;
            float ex = poly->x[j] - poly->x[i], ey = poly->y[j] - poly->y[i];
            float a = area > 0 ? -ey : ey, b = area > 0 ? ex : -ex;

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
        // Unlit: light row 15 is the palette.
        src.surface = NULL;
        src.texture = tex->bits;
        src.clut = portal_ltab816[tex->align][15];
        src.w = tex->w;
        src.h = tex->h;
        src.wlog = tex->wlog;
        DrawPoly(&sp, &m, &src);
    }
}

void draw_region(int cell, const sPortalPoint *points, const sPortalClip *clip)
{
    PortalCell *r = wr_cell[cell];
    sPortalPoint in[PORTAL_MAX_VERTS], out[PORTAL_MAX_VERTS + 8];
    int i, k, n, voff = 0;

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
        sc = (float)(64 >> mip);
        SetupMapping(&anchor, &uc, &vc, sc, sc, &m);
        if (surface) {
            src.surface = surface->bits;
            src.texture = NULL;
            src.clut = NULL;
            src.w = surface->w;
            src.h = surface->h;
            src.wlog = 0;
        } else {
            src.surface = NULL;
            src.texture = texture[mip].bits;
            src.clut = portal_ltab816[texture->align][15];
            src.w = texture[mip].w;
            src.h = texture[mip].h;
            src.wlog = texture[mip].wlog;
        }
        DrawPoly(&sp, &m, &src);
    }
}
