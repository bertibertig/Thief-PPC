// Thief PPC: light tables and the surface cache of the software renderer.
//
// get_cached_surface (portsurf.c, Dromed.exe 0x00547550): a lit polygon is
// drawn from a surface, its texture times its lightmap, built once and
// kept in a cache (PortalPolyRender.cached_surface is the slot). A
// lightmap texel covers 64 >> (mip + 2) texels of the texture; a surface
// wider or higher than 240 pixels is not cached and the raw texture is
// drawn instead. In 16 bits the builders (ptsurf16.asm, pt16_surfbuild_*)
// interpolate the four corners of each lightmap texel bilinearly and look
// the texel up in light row (light >> 4) of the palette's 16-bit light
// table: palmgr_update_pal_slot (palmgr.c 0x0042F9D0) builds it with
// gr_compute_ltab816 (16 dark rows, colour * row / 15; the 8 bright rows
// above are not used by the terrain). compute_lightmap (0x00547430) adds
// the animated lights' maps scaled by their current brightness; their
// brightness is not reconstructed yet, so every animated light is on.
// The original keeps the surfaces in a fixed pool; this cache frees the
// ones the last frame did not use when its budget runs out.

#include "portal_.h"

#include <string.h>

#include "texmem.h"

tPortalLtab *portal_ltab816;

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

int portal_render_init(int width, int height, int rgb555)
{
    int slot, slots = TexmemSlotCount(), row, i, r, g, b;

    if (slots == 0)
        return FALSE;
    portal_width = width;
    portal_height = height;
    if (portal_ltab816 == NULL)
        portal_ltab816 = (tPortalLtab *)f_malloc(sizeof(tPortalLtab) * TEXMEM_MAX_SLOTS);
    for (slot = 0; slot < slots; ++slot) {
        const uchar *pal = TexmemSlotPalette(slot);

        for (row = 0; row < 16; ++row)
            for (i = 0; i < 256; ++i) {
                r = pal[i * 3] * row / 15;
                g = pal[i * 3 + 1] * row / 15;
                b = pal[i * 3 + 2] * row / 15;
                if (rgb555)
                    portal_ltab816[slot][row][i] = (ushort)((r >> 3) << 10 | (g >> 3) << 5 | b >> 3);
                else
                    portal_ltab816[slot][row][i] = (ushort)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
            }
    }
    portal_mip_setup();
    return TRUE;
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

// compute_lightmap: the static map plus the animated lights' maps (all at
// full brightness for now), clamped.
static const uchar *Lightmap(PortalLightMap *lt)
{
    int size = lt->pitch * lt->h, n = 0, i, k;
    ulong mask;

    if (!lt->anim_light_bitmask)
        return lt->data;
    if (size > (int)sizeof(s_aTempLightmap))
        return lt->data;
    memcpy(s_aTempLightmap, lt->data, (size_t)size);
    for (mask = lt->anim_light_bitmask; mask; mask >>= 1)
        if (mask & 1) {
            const uchar *map = lt->data + (++n) * size;

            for (i = 0; i < size; ++i) {
                k = s_aTempLightmap[i] + map[i];
                s_aTempLightmap[i] = (uchar)(k > 255 ? 255 : k);
            }
        }
    return s_aTempLightmap;
}

sPortalSurface *get_cached_surface(PortalPolyRender *render, PortalLightMap *lt, grs_bitmap *texture, int mip)
{
    int ppl = 64 >> (mip + 2), log, w, h, n, x, y, i, j;
    sPortalSurface *surface;
    const uchar *lightmap, *l;
    ushort *out;
    int xmask, ymask, xbase, ybase;
    tPortalLtab *ltab = &portal_ltab816[texture->align];

    if (ppl < 1)
        return NULL;
    w = (lt->w - 1) * ppl;
    h = (lt->h - 1) * ppl;
    if (w <= 0 || h <= 0 || w > MAX_SURFACE_SIZE || h > MAX_SURFACE_SIZE)
        return NULL;
    if (render->cached_surface) {
        surface = &s_aSlot[render->cached_surface].surface;
        if (surface->mip == mip) {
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
    s_aSlot[n].owner = render;
    render->cached_surface = (ushort)n;
    s_nBytes += (long)w * h * 2;
    ++portal_stats.surfaces;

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
                    out[i] = (*ltab)[light >> (8 + 2 * log)][src[(tx + i) & xmask]];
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
