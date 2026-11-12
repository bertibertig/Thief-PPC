// Thief PPC: light tables and the surface cache of the software renderer.
//
// get_cached_surface (portsurf.c, Dromed.exe 0x00547550): a lit polygon is
// drawn from a surface, its texture times its lightmap, built once and
// kept in a cache (PortalPolyRender.cached_surface is the slot). A
// lightmap texel covers 64 >> (mip + 2) texels of the texture; a surface
// wider or higher than 240 pixels is not cached and the raw texture is
// drawn instead. The game mode is 8 bits (render.cpp): the builders
// (pt_surfbuild_8 and its sizes, 0x00548473 with the row helper
// 0x005481C0) interpolate the four corners of each lightmap texel
// bilinearly in 1/16 rows and look the texel up in light row
// (light >> 4) of grd_light_table. The port's surfaces are 16 bits:
// portal_ltab holds those rows already turned into the game palette's
// 16-bit colours, so the pixels are the 8-bit game's.
// compute_lightmap (0x00547430) adds the animated lights' maps scaled by
// their current intensity (animlgt.cpp). The original keeps the surfaces in a
// fixed pool; this cache frees the ones the last frame did not use when
// its budget runs out.
//
// Cluts: the 8-bit mappers send each pixel through the cell's g2pt_clut
// (water haze). Here a clut becomes 16-bit tables once (the palette and
// the light rows through it, a few kept by content), and a surface is
// built through its cell's tables, so it costs nothing per pixel; a
// surface seen through another clut is built again.

#include "portal_.h"

#include <string.h>

#include "animlgt.h"
#include "render.h"
#include "texmem.h"

tPortalLtab portal_ltab;
const ushort *portal_cur_anim_light_index_list;
ushort portal_unlit[256];
const sPortalClut16 *portal_cur_clut;

#define CLUT16_CACHE 4
static sPortalClut16 s_aClut16[CLUT16_CACHE];
static int s_nClut16Next;
static ulong s_nClut16Serial;

#define MAX_SURFACES 8192
#define SURFACE_BUDGET (4L * 1024 * 1024)
#define MAX_SURFACE_SIZE 240

struct sSurfaceSlot {
    sPortalSurface surface;
    PortalPolyRender *owner;
};

static sSurfaceSlot s_aSlot[MAX_SURFACES];
static int s_nNextSlot = 1;
static long s_nBytes;
static uchar s_aTempLightmap[64 * 64];

// A game palette colour in 16 bits, each component the level nearest to
// it on the full scale (the display spreads 5 bits over 0..255), not
// cut off: most of the game's colours are dark, and cutting would lose
// up to a fifth of their brightness.
static ushort Colour16(const uchar *rgb, int rgb555)
{
    int r = (rgb[0] * 31 + 127) / 255, b = (rgb[2] * 31 + 127) / 255;

    if (rgb555)
        return (ushort)(r << 10 | ((rgb[1] * 31 + 127) / 255) << 5 | b);
    return (ushort)(r << 11 | ((rgb[1] * 63 + 127) / 255) << 5 | b);
}

int portal_render_init(int width, int height, int rgb555)
{
    const uchar *pal = TexmemPalette();
    DWORD start = GetTickCount();
    int row, i;

    if (pal == NULL || TexmemSlotCount() == 0 || !init_color_tables(pal))
        return FALSE;
    portal_width = width;
    portal_height = height;
    portal_rgb555 = rgb555;
    for (i = 0; i < 256; ++i)
        portal_unlit[i] = Colour16(pal + i * 3, rgb555);
    for (i = 0; i < CLUT16_CACHE; ++i)
        s_aClut16[i].serial = 0;
    for (row = 0; row < PORTAL_LIGHT_ROWS; ++row)
        for (i = 0; i < 256; ++i)
            portal_ltab[row][i] = portal_unlit[grd_light_table[row * 256 + i]];
    ThiefLogAlways("portal: colour tables in %lu ms", (unsigned long)(GetTickCount() - start));
    portal_mip_setup();
    return TRUE;
}

void portal_set_clut(const uchar *clut)
{
    sPortalClut16 *c;
    int i, row;

    portal_cur_clut = NULL;
    if (clut == NULL)
        return;
    for (i = 0; i < CLUT16_CACHE; ++i)
        if (s_aClut16[i].serial && memcmp(s_aClut16[i].clut, clut, 256) == 0) {
            portal_cur_clut = &s_aClut16[i];
            return;
        }
    c = &s_aClut16[s_nClut16Next];
    s_nClut16Next = (s_nClut16Next + 1) % CLUT16_CACHE;
    memcpy(c->clut, clut, 256);
    c->serial = ++s_nClut16Serial;
    for (i = 0; i < 256; ++i)
        c->unlit[i] = portal_unlit[clut[i]];
    for (row = 0; row < PORTAL_LIGHT_ROWS; ++row)
        for (i = 0; i < 256; ++i)
            c->ltab[row][i] = c->unlit[grd_light_table[row * 256 + i]];
    portal_cur_clut = c;
}

static void FreeSlot(int n)
{
    sSurfaceSlot *slot = &s_aSlot[n];

    if (slot->surface.bits == NULL)
        return;
    f_free(slot->surface.bits);
    s_nBytes -= (long)slot->surface.w * slot->surface.h * 2;
    slot->surface.bits = NULL;
    if (slot->owner)
        slot->owner->cached_surface = 0;
    slot->owner = NULL;
}

void portal_flush_surfaces(void)
{
    int i;

    for (i = 1; i < MAX_SURFACES; ++i)
        FreeSlot(i);
    s_nNextSlot = 1;
}

void portal_surface_frame(void)
{
    portal_stats.surfaces = 0;
}

// A free slot, freeing surfaces the current frame has not used while
// the cache is over its budget or full.
static int AllocSlot(long bytes)
{
    int i, n;

    for (i = 1; i < MAX_SURFACES && s_nBytes + bytes > SURFACE_BUDGET; ++i)
        if (s_aSlot[i].surface.bits && s_aSlot[i].surface.frame != portal_frame)
            FreeSlot(i);
    for (i = 0; i < MAX_SURFACES - 1; ++i) {
        n = s_nNextSlot;
        if (++s_nNextSlot >= MAX_SURFACES)
            s_nNextSlot = 1;
        if (s_aSlot[n].surface.bits == NULL)
            return n;
    }
    for (i = 1; i < MAX_SURFACES; ++i)
        if (s_aSlot[i].surface.frame != portal_frame) {
            FreeSlot(i);
            return i;
        }
    return 0;
}

// Dromed.exe 0x005474A0
void uncache_surface(PortalPolyRender *render)
{
    if (render->cached_surface)
        FreeSlot(render->cached_surface);
}

// compute_lightmap (with set_up_temp_lightmap 0x00547330 and
// add_to_temp_lightmap 0x00547390): the static map plus each animated
// light's map (one per set bit of anim_light_bitmask; bit k is light
// cur_anim_light_index_list[k]) times its intensity / 256, clamped.
static const uchar *Lightmap(PortalLightMap *lt)
{
    int size = lt->pitch * lt->h, n = 0, i, k, bit, intensity;
    ulong mask;

    if (!lt->anim_light_bitmask || portal_cur_anim_light_index_list == NULL)
        return lt->data;
    if (size > (int)sizeof(s_aTempLightmap))
        return lt->data;
    memcpy(s_aTempLightmap, lt->data, (size_t)size);
    for (mask = lt->anim_light_bitmask, bit = 0; mask; mask >>= 1, ++bit)
        if (mask & 1) {
            const uchar *map = lt->data + (++n) * size;

            intensity = portal_anim_light_intensity[portal_cur_anim_light_index_list[bit] % MAX_ANIM_LIGHTS];
            if (intensity == 0)
                continue;
            for (i = 0; i < size; ++i) {
                k = s_aTempLightmap[i] + (map[i] * intensity >> 8);
                s_aTempLightmap[i] = (uchar)(k > 255 ? 255 : k);
            }
        }
    return s_aTempLightmap;
}

// Dromed.exe 0x005474D0: the polygon's lightmap as it is now, w x h
// bytes into bits (the hardware renderer's lightmap textures, porthw.cpp).
void portsurf_update_bits(uchar *bits, int row, PortalLightMap *lt)
{
    const uchar *lightmap = Lightmap(lt);
    int y;

    for (y = 0; y < lt->h; ++y)
        memcpy(bits + y * row, lightmap + y * lt->pitch, lt->w);
}

sPortalSurface *get_cached_surface(PortalPolyRender *render, PortalLightMap *lt, grs_bitmap *texture, int mip)
{
    int ppl = 64 >> (mip + 2), log, w, h, n, x, y, i, j;
    sPortalSurface *surface;
    const uchar *lightmap, *l;
    const ushort (*ltab)[256];
    ushort *out;
    int xmask, ymask, xbase, ybase;

    if (ppl < 1)
        return NULL;
    w = (lt->w - 1) * ppl;
    h = (lt->h - 1) * ppl;
    if (w <= 0 || h <= 0 || w > MAX_SURFACE_SIZE || h > MAX_SURFACE_SIZE)
        return NULL;
    if (render->cached_surface) {
        surface = &s_aSlot[render->cached_surface].surface;
        if (surface->mip == mip && surface->clut == (portal_cur_clut ? portal_cur_clut->serial : 0)) {
            surface->frame = portal_frame;
            return surface;
        }
        FreeSlot(render->cached_surface);
    }
    n = AllocSlot((long)w * h * 2);
    if (n == 0)
        return NULL;
    surface = &s_aSlot[n].surface;
    surface->bits = (ushort *)f_malloc((size_t)w * h * 2);
    if (surface->bits == NULL)
        return NULL;
    surface->w = (short)w;
    surface->h = (short)h;
    surface->mip = (short)mip;
    surface->frame = portal_frame;
    surface->clut = portal_cur_clut ? portal_cur_clut->serial : 0;
    s_aSlot[n].owner = render;
    render->cached_surface = (ushort)n;
    s_nBytes += (long)w * h * 2;
    ++portal_stats.surfaces;

    ltab = portal_cur_clut ? portal_cur_clut->ltab : portal_ltab;
    for (log = 0; (1 << log) < ppl; ++log)
        ;
    lightmap = Lightmap(lt);
    xmask = texture->w - 1;
    ymask = texture->h - 1;
    xbase = lt->base_u * ppl;
    ybase = lt->base_v * ppl;
    for (y = 0; y < lt->h - 1; ++y) {
        l = lightmap + y * lt->pitch;
        for (x = 0; x < lt->w - 1; ++x, ++l) {
            // The corners in light units of 1/16 row (lm * 16), stepped
            // down the texel's rows, then across each row.
            int c00 = l[0] << 4, c10 = l[1] << 4, c01 = l[lt->pitch] << 4, c11 = l[lt->pitch + 1] << 4;
            int left = c00 << log, right = c10 << log;
            int dleft = c01 - c00, dright = c11 - c10;

            out = surface->bits + (y * ppl) * w + x * ppl;
            for (j = 0; j < ppl; ++j) {
                const uchar *src = texture->bits + (((ybase + y * ppl + j) & ymask) << texture->wlog);
                int light = left << log, step = right - left, tx = (xbase + x * ppl) & xmask;

                for (i = 0; i < ppl; ++i) {
                    out[i] = ltab[light >> (8 + 2 * log)][src[(tx + i) & xmask]];
                    light += step;
                }
                left += dleft;
                right += dright;
                out += w;
            }
        }
    }
    return surface;
}
