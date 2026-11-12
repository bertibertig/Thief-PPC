// Thief PPC: the world through lgd3d (portal\ptdrawhw.c and portdraw.c's
// draw_region_lgd3d).
//
// 1.37's hardware frame (portal_render_scene 0x0054B470): the lightmaps
// of the cells in view are preloaded (portal_preload_lightmaps, then
// porthw_end_frame), then the cells are drawn back to front. Without
// multi-texturing draw_region_lgd3d (0x0054DD40) draws a cell's polygons
// with their textures (draw_surface_texture_only 0x005508D0), then the
// lightmaps over them (draw_surface_lightmap_only 0x00551200) blended
// with lgd3d_blend_multiply(portal_hack_blend); portal_hack_blend
// (0x006EC358) is 3: destination colour times source, a plain multiply.
// (With a z-buffer 1.37 draws all cells' lightmaps after all textures,
// z compare on; the port keeps the per-cell order, which needs no
// compare and keeps the objects' place between the cells.)
//
// A polygon's texture coordinates come from its mapping, not from
// screen gradients: with the texel origin O (the anchor vertex moved
// back by u_base, v_base / 4096) and the axes U, V, a vertex P has
// s = ((P-O)·U V·V - (P-O)·V U·V) / (U·U V·V - (U·V)²) and t alike;
// one unit is 64 texels of the full-size texture, so u = s * 64 / w.
// The lightmap has 4 texels per unit and starts at base_u, base_v:
// u = (4 s - base_u + lm_u0) / 64 in its 64x64 atlas (0x00551200: scale
// 2^(2 - wlog), offset (lm_u0 - base_u) / 4).
//
// The mip level is compute_mip's, one more while the texture is wider
// than 128 (0x005508D0: "0 < mip || 0x80 < w"). Sky polygons show the
// sky box; water surfaces (medium boundaries, polygon flag 0x10) are
// queued and drawn blended (below).
//
// Port: the polygons are clipped to the view volume in camera space, so
// every vertex keeps its exact 1/z and texture coordinates (the original
// clips r3s_points with r3_clip_polygon), and only rejected against the
// cell's clip region, as portclip_clip_polygon is used here in 1.37.
// RAVE does not clip: no vertex may leave the picture.

#include "portal_.h"

#include <math.h>
#include <string.h>

#include "config.h"
#include "h2ocolor.h"
#include "lgd3d.h"
#include "objmodel.h"
#include "porthw.h"
#include "portwatr.h"
#include "texmem.h"
#include "thief_platform.h"

#define PORTAL_SPLITS_OBJECT 0x10      // a medium boundary (water surface)
#define MAX_HW_VERTS (PORTAL_MAX_VERTS + 16)

int portal_hack_blend = BLEND_SRC_DEST;    // Dromed.exe 0x006EC358
int portal_hw_debug;

// A vertex in camera space with what is interpolated across the polygon.
struct sHwVert {
    float x, y, z;
    float u, v;        // texture
    float lu, lv;      // lightmap
    float i;           // light
};

// Keeps the part where a*x + b*y + c*z + d >= 0.
static int ClipPlane(int n, const sHwVert *in, sHwVert *out, float a, float b, float c, float d)
{
    int i, m = 0;
    float d0, d1;

    if (n < 3)
        return 0;
    d0 = a * in[0].x + b * in[0].y + c * in[0].z + d;
    for (i = 0; i < n; ++i, d0 = d1) {
        const sHwVert *p = &in[i], *q = &in[i + 1 == n ? 0 : i + 1];

        d1 = a * q->x + b * q->y + c * q->z + d;
        if (d0 >= 0 && m < MAX_HW_VERTS)
            out[m++] = *p;
        if ((d0 >= 0) != (d1 >= 0) && m < MAX_HW_VERTS) {
            float t = d0 / (d0 - d1);
            sHwVert *o = &out[m++];

            o->x = p->x + (q->x - p->x) * t;
            o->y = p->y + (q->y - p->y) * t;
            o->z = p->z + (q->z - p->z) * t;
            o->u = p->u + (q->u - p->u) * t;
            o->v = p->v + (q->v - p->v) * t;
            o->lu = p->lu + (q->lu - p->lu) * t;
            o->lv = p->lv + (q->lv - p->lv) * t;
            o->i = p->i + (q->i - p->i) * t;
        }
    }
    return m;
}

// The view volume: the near plane and the picture's four sides. a holds
// the polygon, b is scratch; returns where the result is.
static sHwVert *ClipView(int *pn, sHwVert *a, sHwVert *b)
{
    int n = *pn;

    n = ClipPlane(n, a, b, 0, 0, 1, -PORTAL_NEAR_Z);
    n = ClipPlane(n, b, a, portal_focal, 0, portal_cx, 0);
    n = ClipPlane(n, a, b, -portal_focal, 0, portal_width - portal_cx, 0);
    n = ClipPlane(n, b, a, 0, portal_focal, portal_cy, 0);
    n = ClipPlane(n, a, b, 0, -portal_focal, portal_height - portal_cy, 0);
    *pn = n;
    return b;
}

static void Project(int n, const sHwVert *v, float *sx, float *sy)
{
    int i;

    for (i = 0; i < n; ++i) {
        float iz = portal_focal / v[i].z;

        sx[i] = portal_cx + v[i].x * iz;
        sy[i] = portal_cy + v[i].y * iz;
    }
}

// FALSE when the polygon is outside the clip region's bounds.
static int InRegion(int n, const float *sx, const float *sy, const sPortalClip *c)
{
    float lo[4], hi[4];
    int i, k;

    for (k = 0; k < 4; ++k) {
        lo[k] = 1e30f;
        hi[k] = -1e30f;
    }
    for (i = 0; i < n; ++i) {
        float value[4] = { sx[i], sy[i], sx[i] + sy[i], sx[i] - sy[i] };

        for (k = 0; k < 4; ++k) {
            if (value[k] < lo[k])
                lo[k] = value[k];
            if (value[k] > hi[k])
                hi[k] = value[k];
        }
    }
    for (k = 0; k < 4; ++k)
        if (hi[k] <= c->lo[k] || lo[k] >= c->hi[k])
            return FALSE;
    return TRUE;
}

// The fan as r3s_points: texture coordinates u, v or the lightmap's.
static void MakePoints(int n, const sHwVert *v, const float *sx, const float *sy, int lightmap, r3s_point *out)
{
    int i;

    for (i = 0; i < n; ++i) {
        r3s_point *p = &out[i];

        p->p.x = v[i].x;
        p->p.y = v[i].y;
        p->p.z = v[i].z;
        p->ccodes = 0;
        p->grp.sx = (fix)(sx[i] * 65536.0f);
        p->grp.sy = (fix)(sy[i] * 65536.0f);
        p->grp.w = 1.0f / v[i].z;
        p->grp.flags = 0;
        p->grp.i = v[i].i;
        p->grp.u = lightmap ? v[i].lu : v[i].u;
        p->grp.v = lightmap ? v[i].lv : v[i].v;
    }
}

static void Handles(int n, r3s_point *points, r3s_phandle *list)
{
    int i;

    for (i = 0; i < n; ++i)
        list[i] = &points[i];
}

struct sTexMap {
    mxs_vector o, u, v;
    float uu, vv, uv, denom;
};

static void MapSetup(sTexMap *m)
{
    m->uu = m->u.x * m->u.x + m->u.y * m->u.y + m->u.z * m->u.z;
    m->vv = m->v.x * m->v.x + m->v.y * m->v.y + m->v.z * m->v.z;
    m->uv = m->u.x * m->v.x + m->u.y * m->v.y + m->u.z * m->v.z;
    m->denom = m->uu * m->vv - m->uv * m->uv;
    m->denom = m->denom != 0.0f ? 1.0f / m->denom : 0.0f;
}

static inline void MapPoint(const sTexMap *m, float x, float y, float z, float *s, float *t)
{
    float dx = x - m->o.x, dy = y - m->o.y, dz = z - m->o.z;
    float du = dx * m->u.x + dy * m->u.y + dz * m->u.z, dv = dx * m->v.x + dy * m->v.y + dz * m->v.z;

    *s = (du * m->vv - dv * m->uv) * m->denom;
    *t = (dv * m->uu - du * m->uv) * m->denom;
}

// The sky box in a sky polygon (camera space, clipped to the view): its
// faces cut to the polygon's outline, far away so that everything else
// is in front. The faces' coordinates run from half a texel inside to
// half a texel inside (0x005508D0's portal_clip_num case: scale
// (w - 1) / w, offset 1 / 2w), so filtering does not wrap at the edges.
#define SKY_SIZE 100.0f

static void DrawSkyHw(int count, const float *px, const float *py)
{
    float area = 0;
    int f, i, k;

    for (i = 0; i < count; ++i) {
        int j = i + 1 == count ? 0 : i + 1;

        area += px[i] * py[j] - px[j] * py[i];
    }
    for (f = 0; f < 6; ++f) {
        grs_bitmap *tex;
        mxs_vector corner[4], origin, u, v;
        sHwVert a[MAX_HW_VERTS], b[MAX_HW_VERTS], *poly = a, *other = b, *swap;
        sTexMap map;
        r3s_point points[MAX_HW_VERTS];
        r3s_phandle list[MAX_HW_VERTS];
        float sx[MAX_HW_VERTS], sy[MAX_HW_VERTS], su, sv, ou, ov;
        int n = 4;

        if (!portal_sky_face(f, &tex, corner, &origin, &u, &v))
            continue;
        portal_dir_to_camera(&origin, &map.o);
        portal_dir_to_camera(&u, &map.u);
        portal_dir_to_camera(&v, &map.v);
        MapSetup(&map);
        su = (float)(tex->w - 1) / tex->w;
        sv = (float)(tex->h - 1) / tex->h;
        ou = 0.5f / tex->w;
        ov = 0.5f / tex->h;
        for (k = 0; k < 4; ++k) {
            mxs_vector c;
            float s, t;

            portal_dir_to_camera(&corner[k], &c);
            MapPoint(&map, c.x, c.y, c.z, &s, &t);
            a[k].x = c.x * SKY_SIZE;
            a[k].y = c.y * SKY_SIZE;
            a[k].z = c.z * SKY_SIZE;
            a[k].u = s * su + ou;
            a[k].v = t * sv + ov;
            a[k].lu = a[k].lv = 0;
            a[k].i = 1.0f;
        }
        n = ClipPlane(n, poly, other, 0, 0, 1, -PORTAL_NEAR_Z);
        swap = poly, poly = other, other = swap;
        // Inside the sky polygon: each edge's half-plane a x + b y + c >= 0
        // on the screen is a plane through the eye.
        for (i = 0; i < count && n >= 3; ++i) {
            int j = i + 1 == count ? 0 : i + 1;
            float ex = px[j] - px[i], ey = py[j] - py[i];
            float ea = area > 0 ? -ey : ey, eb = area > 0 ? ex : -ex, ec;

            if (ex * ex + ey * ey < 1e-4f)
                continue;
            ec = -(ea * px[i] + eb * py[i]);
            n = ClipPlane(n, poly, other, ea * portal_focal, eb * portal_focal, ea * portal_cx + eb * portal_cy + ec,
                          0);
            swap = poly, poly = other, other = swap;
        }
        if (n < 3)
            continue;
        Project(n, poly, sx, sy);
        MakePoints(n, poly, sx, sy, FALSE, points);
        Handles(n, points, list);
        lgd3d_set_texture(tex);
        lgd3d_trifan(n, list);
    }
}

// Water surfaces (medium boundaries, polygon flag 0x10).
//
// portal_setup_water_hack (0x0054E910) makes an ARGB 4:4:4:4 palette for
// each water texture from its 8:8:8 palette (0x0054EB60), the water's
// colour and its alpha (15 * alpha, truncated): of a transparent texture
// (BMF_TRANS) the texels are opaque and index 0 is the water's colour at
// the water's alpha; of an opaque one every texel has the water's alpha.
// The surface is drawn blended through that palette
// (lgd3d_set_alpha_pal): at once without a z-buffer (0x0054FC20), else
// queued (0x0054FAE0) and drawn by portal_render_water_polys
// (0x0054EC00) when the object sorter reaches it. Its texture
// coordinates lose the whole numbers of the first vertex' (times
// hw_water_tex_scale 0x006EC3E4 = 1). The setup's caller
// cam_render_scene (rendloop.c 0x0043FA00) after the scene, in hardware
// mode only: with the camera in water (its cell's medium 2) the whole
// picture is blended with the water bank's colour at its alpha (the
// software modes haze through cluts instead). Port: bank 0's default
// colour and alpha 0.35 as above; the flash bomb and the fade, which
// 1.37 mixes into the same polygon, come with their systems.
void portal_render_water_overlay(int cell)
{
    static const short corner[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
    const uchar *colour;
    r3s_point points[4];
    r3s_phandle list[4];
    int i;

    if (cell < 0 || wr_cell[cell]->medium != MEDIA_WATER)
        return;
    colour = GetWaterColorForBank(0);
    for (i = 0; i < 4; ++i) {
        memset(&points[i], 0, sizeof(points[i]));
        points[i].grp.sx = (fix)(corner[i][0] * portal_width) << 16;
        points[i].grp.sy = (fix)(corner[i][1] * portal_height) << 16;
        points[i].grp.w = 1.0f;
        points[i].grp.i = 1.0f;
        list[i] = &points[i];
    }
    lgd3d_set_colour(colour[0], colour[1], colour[2]);
    lgd3d_set_alpha(0.35f);
    lgd3d_set_blend(TRUE);
    lgd3d_poly(4, list);
    lgd3d_set_blend(FALSE);
    lgd3d_set_alpha(1.0f);
}

// WaterColorSetupTextures (h2ocolor.cpp) takes colour and alpha from the
// texture's WaterColor property, default 40, 50, 10 and 0.35.
//
// Port: the 1.37 table is indexed by the texture's align, which the
// setup overwrites with the index; here the entry is found by the
// bitmap, and align stays the palette slot. A cell's surfaces are drawn
// after the cell's objects with the z compare on, so what stands in the
// water shows through and what is in front stays in front.
#define MAX_WATER_TEXTURES 8
#define MAX_WATER_POINTS 1024
#define MAX_WATER_POLYS 256

struct water_info {
    ushort pal[256];
    grs_bitmap *tex;           // the mip levels' first
};

static water_info water_info_list[MAX_WATER_TEXTURES];
static int num_water_textures;
static r3s_point water_points[MAX_WATER_POINTS];
static short water_polys[MAX_WATER_POLYS];
static grs_bitmap *water_textures[MAX_WATER_POLYS];
static int num_water_points;
int num_water_polys;

// Dromed.exe 0x0054EB60
static void init_water_pal(water_info *info, ushort alpha, ushort argb, const uchar *pal24)
{
    int i;

    info->pal[0] = argb;
    for (i = 1; i < 256; ++i)
        info->pal[i] = (ushort)(alpha + ((pal24[3 * i] >> 4) << 8) + ((pal24[3 * i + 1] >> 4) << 4) +
                                (pal24[3 * i + 2] >> 4));
}

// Dromed.exe 0x0054E910
void portal_setup_water_hack(int num_textures, grs_bitmap **tex_list, const float *alpha_list, const int *rgb_list)
{
    int i;

    num_water_textures = 0;
    if (num_textures <= 0 || !g_lgd3d)
        return;
    if (num_textures > MAX_WATER_TEXTURES)
        num_textures = MAX_WATER_TEXTURES;
    for (i = 0; i < num_textures; ++i) {
        water_info *info = &water_info_list[i];
        grs_bitmap *tex = tex_list[i];
        const uchar *pal24 = TexmemSlotPalette(tex->align);
        ushort alpha = (ushort)((int)(15.0f * alpha_list[i]) << 12);

        info->tex = tex;
        if (pal24 == NULL)
            pal24 = TexmemPalette();
        if (tex->flags & BMF_TRANS)
            init_water_pal(info, 0xF000, (ushort)(alpha + ((rgb_list[3 * i] >> 4) << 8) +
                                                  ((rgb_list[3 * i + 1] >> 4) << 4) + (rgb_list[3 * i + 2] >> 4)),
                           pal24);
        else
            init_water_pal(info, alpha, (ushort)(alpha + ((pal24[0] >> 4) << 8) + ((pal24[1] >> 4) << 4) +
                                                 (pal24[2] >> 4)), pal24);
    }
    num_water_textures = num_textures;
}

// Dromed.exe 0x0054EBE0
void portal_cleanup_water_hack(void)
{
    portal_setup_water_hack(0, NULL, NULL, NULL);
}

static const ushort *WaterPal(const grs_bitmap *tex)
{
    int i;

    for (i = 0; i < num_water_textures; ++i)
        if (tex >= water_info_list[i].tex && tex < water_info_list[i].tex + TEXMEM_MAX_MIPS)
            return water_info_list[i].pal;
    return water_info_list[0].pal;
}

// Dromed.exe 0x0054FAE0
static void queue_water_poly(grs_bitmap *tex, int n, const r3s_point *vlist)
{
    r3s_point *dest;
    float u_offset, v_offset;
    int i;

    if (num_water_textures == 0 || num_water_polys >= MAX_WATER_POLYS || num_water_points + n > MAX_WATER_POINTS)
        return;
    water_textures[num_water_polys] = tex;
    water_polys[num_water_polys] = (short)n;
    dest = &water_points[num_water_points];
    u_offset = floorf(vlist[0].grp.u);
    v_offset = floorf(vlist[0].grp.v);
    for (i = 0; i < n; ++i) {
        dest[i] = vlist[i];
        dest[i].grp.u -= u_offset;
        dest[i].grp.v -= v_offset;
    }
    num_water_points += n;
    ++num_water_polys;
}

// Dromed.exe 0x0054EC00: the surfaces queued, all of them.
void portal_render_water_polys(void)
{
    r3s_phandle list[MAX_HW_VERTS];
    r3s_point *next = water_points;
    int i;

    if (num_water_polys == 0)
        return;
    lgd3d_set_zcompare(TRUE);
    lgd3d_set_blend(TRUE);
    for (i = 0; i < num_water_polys; ++i) {
        Handles(water_polys[i], next, list);
        next += water_polys[i];
        lgd3d_set_alpha_pal(WaterPal(water_textures[i]));
        lgd3d_set_texture(water_textures[i]);
        lgd3d_trifan(water_polys[i], list);
    }
    lgd3d_set_alpha_pal(NULL);
    lgd3d_set_blend(FALSE);
    lgd3d_set_zcompare(FALSE);
    num_water_polys = num_water_points = 0;
}

// WaterColorSetupTextures (h2ocolor.cpp): every water
// texture of the mission with its colour and alpha. Port: the default
// colour of the water banks and the default alpha 0.35 (the WaterColor
// property is not reconstructed yet).
static void WaterColorSetupTextures(void)
{
    grs_bitmap *tex[MAX_WATER_TEXTURES];
    float alpha[MAX_WATER_TEXTURES];
    int rgb[3 * MAX_WATER_TEXTURES], n = 0, id;

    for (id = 0; id < 256 && n < MAX_WATER_TEXTURES; ++id) {
        const uchar *colour = GetWaterColorForBank(0);

        if (!TexmemIsWater(id) || (tex[n] = TexmemGetHw(id)) == NULL)
            continue;
        alpha[n] = 0.35f;
        rgb[3 * n] = colour[0];
        rgb[3 * n + 1] = colour[1];
        rgb[3 * n + 2] = colour[2];
        ++n;
    }
    portal_setup_water_hack(n, tex, alpha, rgb);
    ThiefLogAlways("portal: %d water textures for lgd3d", n);
}

// The lightmap fans of the cell being drawn, for its second pass.
#define MAX_LM_POINTS 2048
#define MAX_LM_POLYS 256
static r3s_point s_aLmPoint[MAX_LM_POINTS];
static struct {
    grs_bitmap *lm;
    short first, n;
} s_aLmPoly[MAX_LM_POLYS];
static int s_nLmPoints, s_nLmPolys;

// draw_surface_lightmap_only for the fans collected.
static void DrawLightmaps(void)
{
    r3s_phandle list[MAX_HW_VERTS];
    int i;

    if (portal_hw_debug & 16)
        s_nLmPoints = s_nLmPolys = 0;
    if (s_nLmPolys == 0)
        return;
    // As 1.37's lightmap pass with a z-buffer (portal_render_scene): z
    // compare on, so a lightmap only darkens its own polygon's pixels.
    lgd3d_set_zcompare(TRUE);
    lgd3d_blend_multiply(portal_hack_blend);
    lgd3d_set_blend(TRUE);
    for (i = 0; i < s_nLmPolys; ++i) {
        Handles(s_aLmPoly[i].n, &s_aLmPoint[s_aLmPoly[i].first], list);
        lgd3d_set_texture(s_aLmPoly[i].lm);
        lgd3d_trifan(s_aLmPoly[i].n, list);
    }
    lgd3d_blend_normal();
    lgd3d_set_blend(FALSE);
    lgd3d_set_zcompare(FALSE);
    s_nLmPoints = s_nLmPolys = 0;
}

// portal_preload_lightmaps: the lightmaps of the cell's polygons facing
// the camera into their atlas; those whose animated lights changed are
// written again.
void portal_preload_lightmaps(int cell)
{
    PortalCell *r = wr_cell[cell];
    ulong changed = r->changed_anim_light_bitmask;
    int i;

    if (r->light_list == NULL)
        return;
    portal_cur_anim_light_index_list = r->anim_light_index_list;
    for (i = 0; i < r->num_render_polys; ++i) {
        PortalPolygon *poly = &r->poly_list[i];
        PortalLightMap *lt = &r->light_list[i];

        if (poly->flags & RENDER_DOESNT_LIGHT)
            continue;
        if (lt->anim_light_bitmask & changed)
            porthw_uncache_lightmap(&r->render_list[i]);
        if (PortalDistPointFromPlane(&r->plane_list[poly->planeid], &portal_camera_loc) > 0)
            porthw_preload_lightmap(&r->render_list[i], lt);
    }
    r->changed_anim_light_bitmask = 0;
}

void draw_region_lgd3d(int cell, const sPortalPoint *points, const sPortalClip *clip)
{
    PortalCell *r = wr_cell[cell];
    int i, k, n, voff = 0;

    s_nLmPoints = s_nLmPolys = 0;
    for (i = 0; i < r->num_render_polys; voff += r->poly_list[i].num_vertices, ++i) {
        PortalPolygon *poly = &r->poly_list[i];
        PortalPolyRender *render = &r->render_list[i];
        PortalLightMap *lt = r->light_list ? &r->light_list[i] : NULL;
        PortalPlane *plane = &r->plane_list[poly->planeid];
        sHwVert a[MAX_HW_VERTS], b[MAX_HW_VERTS], *v;
        r3s_point pts[MAX_HW_VERTS];
        r3s_phandle list[MAX_HW_VERTS];
        float sx[MAX_HW_VERTS], sy[MAX_HW_VERTS];
        grs_bitmap *texture;
        hw_render_info hw;
        sTexMap map;
        int mip;

        // check_surface_visible
        if (PortalDistPointFromPlane(plane, &portal_camera_loc) <= 0)
            continue;
        if (poly->num_vertices > PORTAL_MAX_VERTS)
            continue;
        texture = render->texture_id < BACKHACK_IDX ? TexmemGetHw(render->texture_id) : NULL;
        hw.lm = NULL;
        if (texture != NULL) {
            float us, vs;

            // A water surface has no lightmap pass (0x00551200 leaves
            // flag 0x10 out).
            if (lt != NULL && !(poly->flags & (RENDER_DOESNT_LIGHT | PORTAL_SPLITS_OBJECT)))
                porthw_get_cached_lightmap(&hw, render, lt);
            if (poly->motion_index && portal_cell_motion[poly->motion_index].in_motion) {
                portal_position_portal_texture(&map.u, &map.v, &map.o, render, plane,
                                               &portal_cell_motion[poly->motion_index]);
            } else {
                mxs_vector anchor = r->vpool[r->vertex_list[voff + render->texture_anchor]];
                sPortalPoint pc;
                float usc = render->u_base * (1.0f / 4096.0f), vsc = render->v_base * (1.0f / 4096.0f);

                anchor.x -= render->tex_u.x * usc + render->tex_v.x * vsc;
                anchor.y -= render->tex_u.y * usc + render->tex_v.y * vsc;
                anchor.z -= render->tex_u.z * usc + render->tex_v.z * vsc;
                portal_to_camera(&anchor, &pc);
                map.o.x = pc.x;
                map.o.y = pc.y;
                map.o.z = pc.z;
                portal_dir_to_camera(&render->tex_u, &map.u);
                portal_dir_to_camera(&render->tex_v, &map.v);
            }
            MapSetup(&map);
            us = 64.0f / texture->w;
            vs = 64.0f / texture->h;
            for (k = 0; k < poly->num_vertices; ++k) {
                const sPortalPoint *p = &points[r->vertex_list[voff + k]];
                float s, t;

                MapPoint(&map, p->x, p->y, p->z, &s, &t);
                a[k].x = p->x;
                a[k].y = p->y;
                a[k].z = p->z;
                a[k].u = s * us;
                a[k].v = t * vs;
                if (hw.lm != NULL) {
                    a[k].lu = (s * 4.0f + hw.lm_u0 - lt->base_u) * (1.0f / 64.0f);
                    a[k].lv = (t * 4.0f + hw.lm_v0 - lt->base_v) * (1.0f / 64.0f);
                } else {
                    a[k].lu = a[k].lv = 0;
                }
                a[k].i = 1.0f;
            }
        } else {
            for (k = 0; k < poly->num_vertices; ++k) {
                const sPortalPoint *p = &points[r->vertex_list[voff + k]];

                memset(&a[k], 0, sizeof(a[k]));
                a[k].x = p->x;
                a[k].y = p->y;
                a[k].z = p->z;
            }
        }
        n = poly->num_vertices;
        v = ClipView(&n, a, b);
        if (n < 3)
            continue;
        Project(n, v, sx, sy);
        if (!InRegion(n, sx, sy, clip))
            continue;
        ++portal_stats.polys;
        if (texture == NULL) {
            // draw_background_hack
            DrawSkyHw(n, sx, sy);
            continue;
        }
        mip = portal_compute_mip(render, plane);
        while ((mip > 0 || texture->w > 128) && texture[1].w != 0) {
            ++texture;
            --mip;
        }
        MakePoints(n, v, sx, sy, FALSE, pts);
        if (poly->flags & PORTAL_SPLITS_OBJECT) {
            queue_water_poly(texture, n, pts);
            continue;
        }
        Handles(n, pts, list);
        lgd3d_set_texture(texture);
        lgd3d_trifan(n, list);
        if (hw.lm != NULL) {
            if (s_nLmPolys >= MAX_LM_POLYS || s_nLmPoints + n > MAX_LM_POINTS)
                DrawLightmaps();
            MakePoints(n, v, sx, sy, TRUE, &s_aLmPoint[s_nLmPoints]);
            s_aLmPoly[s_nLmPolys].lm = hw.lm;
            s_aLmPoly[s_nLmPolys].first = (short)s_nLmPoints;
            s_aLmPoly[s_nLmPolys].n = (short)n;
            s_nLmPoints += n;
            ++s_nLmPolys;
        }
    }
    DrawLightmaps();
}

// A model polygon (rendobj.cpp; md's lgd3d primitives): the vertices'
// light modulates the texture; a solid polygon is the palette colour
// shaded. The mip level is the one whose texels come closest to the
// pixels, from the polygon's area in the texture and on the screen.
void portal_draw_model_poly_lgd3d(int n, const sPortalModelVertex *in, grs_bitmap *texture, int colour,
                                  const sPortalClip *clip)
{
    sHwVert a[MAX_HW_VERTS], b[MAX_HW_VERTS], *v;
    r3s_point pts[MAX_HW_VERTS];
    r3s_phandle list[MAX_HW_VERTS];
    float sx[MAX_HW_VERTS], sy[MAX_HW_VERTS];
    int k;

    if (n < 3 || n > PORTAL_MAX_VERTS)
        return;
    for (k = 0; k < n; ++k) {
        a[k].x = in[k].x;
        a[k].y = in[k].y;
        a[k].z = in[k].z;
        a[k].u = in[k].u;
        a[k].v = in[k].v;
        a[k].lu = a[k].lv = 0;
        a[k].i = in[k].i;
    }
    v = ClipView(&n, a, b);
    if (n < 3)
        return;
    Project(n, v, sx, sy);
    if (!InRegion(n, sx, sy, clip))
        return;
    ++portal_stats.polys;
    MakePoints(n, v, sx, sy, FALSE, pts);
    Handles(n, pts, list);
    if (texture != NULL) {
        float screen = 0, tex = 0, ratio;

        for (k = 1; k + 1 < n; ++k) {
            screen += (sx[k] - sx[0]) * (sy[k + 1] - sy[0]) - (sx[k + 1] - sx[0]) * (sy[k] - sy[0]);
            tex += (v[k].u - v[0].u) * (v[k + 1].v - v[0].v) - (v[k + 1].u - v[0].u) * (v[k].v - v[0].v);
        }
        screen = fabsf(screen);
        ratio = screen > 0.01f ? fabsf(tex) * texture->w * texture->h / screen : 0.0f;
        // texels per pixel, squared
        while (ratio >= 4.0f && texture[1].w != 0 && !(portal_hw_debug & 2)) {
            ratio *= 0.25f;
            ++texture;
        }
        if (portal_hw_debug & 8) {
            static int s_nLogged;

            if (s_nLogged < 60) {
                ++s_nLogged;
                ThiefLogAlways("hwdebug: model poly n %d light %.3f %.3f %.3f z %.2f texture %dx%d type %d flags %d "
                               "align %d ratio %.2f", n, v[0].i, v[1].i, v[2].i, v[0].z, texture->w, texture->h,
                               texture->type, texture->flags, texture->align, ratio);
            }
        }
        lgd3d_set_texture(texture);
        if (portal_hw_debug & 1)
            lgd3d_trifan(n, list);
        else
            lgd3d_lit_trifan(n, list);
    } else {
        const uchar *pal = TexmemPalette();

        if (pal == NULL)
            return;
        lgd3d_set_colour(pal[colour * 3], pal[colour * 3 + 1], pal[colour * 3 + 2]);
        lgd3d_spoly(n, list);
    }
}

// Port: what scrnman.c's ScrnInit3d (lgd3d_init, then porthw_init through
// the renderer's start) and palmgr's slot updates do for the stand-in
// game mode: the device for a width x height picture, the texture
// palettes, the lightmap cache. FALSE: stay in software.
int portal_lgd3d_init(int width, int height, int zbuffer)
{
    lgd3ds_device_info info;
    int slot;

    // Port, for tests: every texture converted to 16 bits.
    if (config_get_raw("lgd3d_16bit", NULL, 0))
        lgd3d_disable_palette();
    else
        lgd3d_enable_palette();
    info.flags = LGD3DF_OK | LGD3DF_SPEW | (zbuffer ? LGD3DF_ZBUFFER : 0);
    info.width = width;
    info.height = height;
    if (!lgd3d_init(&info))
        return FALSE;
    g_lgd3d = TRUE;
    g_zbuffer = (info.flags & LGD3DF_ZBUFFER) != 0;
    for (slot = 0; slot < TexmemSlotCount(); ++slot)
        lgd3d_set_pal_slot(0, 256, TexmemSlotPalette(slot), slot);
    // SetZNearFar's defaults (render.cpp 0x006ADEC0: 0.25 and 256).
    lgd3d_set_znearfar(0.25, 256.0);
    porthw_init();
    WaterColorSetupTextures();
    return TRUE;
}

void portal_lgd3d_term(void)
{
    if (!g_lgd3d)
        return;
    portal_cleanup_water_hack();
    porthw_shutdown();
    lgd3d_shutdown();
    g_lgd3d = FALSE;
}
