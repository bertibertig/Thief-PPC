// Thief PPC: the lightmaps of the hardware renderer (portal\porthw.c).
//
// The software renderer multiplies texture and lightmap into a cached
// surface per polygon; the hardware draws the texture and then the
// lightmap over it (ptdrawhw.cpp). The lightmaps of the polygons in
// view are packed into 64x64 8-bit textures with a grey palette
// (porthw_preload_lightmap 0x00555160 with its allocator 0x00555230):
// a texture is cut into strips of one height (the lightmap's, rounded up
// to 4, from 32 on to 8), a strip is filled from the left.
// PortalPolyRender.cached_surface is the lightmap's element (0: none),
// as it is the surface cache's slot in software. 1.37 starts with 2048
// elements, 384 strips and 32 textures (porthw_init 0x00554F70) and
// grows by a quarter; when the textures run out the one unused for
// longest is emptied (its elements' polygons forget them). A lightmap
// with a dynamic or animated light is written again when its light
// changes, and porthw_end_frame (0x00554E80) reloads the textures that
// changed before the frame is drawn.
//
// Port: the largest lightmap is 64 (the atlas' size). 1.37's limit in
// 0x00555230 is not read out yet; miss1 has lightmaps of 40 and 50.

#include "porthw.h"

#include <stdlib.h>
#include <string.h>

#include "lgd3d.h"
#include "portal_.h"
#include "thief_platform.h"

int g_lgd3d;
int g_zbuffer;

#define TEX_SIZE 64
#define HWF_DYNAMIC 8          // a dynamic light is in the lightmap
#define HWF_UPDATED 16         // the texture's bits changed this frame
#define LIGHTMAP_SLOT 15       // the grey palette's slot (pt_lightmap_pal_index)

struct porthw_elem {
    ushort *ptr;               // the polygon's cached_surface
    int frame;                 // last used, -1: to be rebuilt
    int next_elem;
    char u0, v0;
    uchar flags;
    uchar texture_index;
};

struct porthw_strip {
    int elem_index;
    int next_strip;
    char w, h, v0;             // w: what is left of the width
};

struct porthw_texture {
    grs_bitmap bm;
    int strip_index;
    int frame;
    int h;                     // rows not yet in a strip
    int next_texture;
    int flags;
    int loaded;
};

static porthw_texture *texture_list;
static porthw_strip *strip_list;
static porthw_elem *elem_list;
static int max_strips, max_textures, max_elems;
static int num_strips, num_textures, num_elems;
static int base_texture, free_strip_index, free_elem_index;
static int cur_frame;

// The strips and elements of a texture go back to the free lists; the
// polygons lose their lightmaps.
static void free_texture(int index)
{
    porthw_texture *texture = &texture_list[index];
    int *link, s, e, last, lastStrip = -1;

    for (link = &base_texture; *link != -1; link = &texture_list[*link].next_texture)
        if (*link == index) {
            *link = texture->next_texture;
            break;
        }
    for (s = texture->strip_index; s != -1; s = strip_list[s].next_strip) {
        last = -1;
        for (e = strip_list[s].elem_index; e != -1; e = elem_list[e].next_elem) {
            if (elem_list[e].ptr != NULL)
                *elem_list[e].ptr = 0;
            elem_list[e].ptr = NULL;
            last = e;
        }
        if (last != -1) {
            elem_list[last].next_elem = free_elem_index;
            free_elem_index = strip_list[s].elem_index;
        }
        lastStrip = s;
    }
    if (lastStrip != -1) {
        strip_list[lastStrip].next_strip = free_strip_index;
        free_strip_index = texture->strip_index;
    }
    texture->strip_index = -1;
}

static int init_texture(int index)
{
    porthw_texture *texture = &texture_list[index];
    uchar *bits = (uchar *)f_malloc(TEX_SIZE * TEX_SIZE);

    if (bits == NULL)
        return FALSE;
    memset(bits, 0, TEX_SIZE * TEX_SIZE);
    gr_init_bitmap(&texture->bm, bits, BMT_FLAT8, 0, TEX_SIZE, TEX_SIZE);
    texture->bm.align = LIGHTMAP_SLOT;
    texture->loaded = FALSE;
    texture->frame = 0;
    return TRUE;
}

// The texture unused for longest, or a new one when all were used this
// frame.
static int get_free_texture(void)
{
    int index, oldest = -1, frame = cur_frame;

    for (index = base_texture; index != -1; index = texture_list[index].next_texture)
        if (texture_list[index].frame <= frame) {
            frame = texture_list[index].frame;
            oldest = index;
        }
    if (oldest != -1 && frame < cur_frame) {
        free_texture(oldest);
        return oldest;
    }
    if (num_textures >= max_textures) {
        int grown = max_textures + (max_textures >> 2);
        porthw_texture *list;

        if (grown > 256)
            return -1;     // an elem's texture_index is a byte
        list = (porthw_texture *)realloc(texture_list, (size_t)grown * sizeof(porthw_texture));
        if (list == NULL)
            return -1;
        texture_list = list;
        max_textures = grown;
    }
    if (!init_texture(num_textures))
        return -1;
    return num_textures++;
}

static int alloc_texture(void)
{
    int index;
    porthw_texture *texture;

    if (num_textures < max_textures) {
        if (!init_texture(num_textures))
            return -1;
        index = num_textures++;
    } else if ((index = get_free_texture()) < 0) {
        return -1;
    }
    texture = &texture_list[index];
    texture->flags = 0;
    texture->next_texture = base_texture;
    texture->h = TEX_SIZE;
    texture->strip_index = -1;
    base_texture = index;
    return index;
}

static int alloc_strip(porthw_texture *texture, int h)
{
    int index;
    porthw_strip *strip;

    if (free_strip_index != -1) {
        index = free_strip_index;
        free_strip_index = strip_list[index].next_strip;
    } else {
        if (num_strips >= max_strips) {
            int grown = max_strips + (max_strips >> 2);
            porthw_strip *list = (porthw_strip *)realloc(strip_list, (size_t)grown * sizeof(porthw_strip));

            if (list == NULL)
                return -1;
            strip_list = list;
            max_strips = grown;
        }
        index = num_strips++;
    }
    strip = &strip_list[index];
    strip->next_strip = texture->strip_index;
    strip->h = (char)h;
    strip->w = TEX_SIZE;
    strip->elem_index = -1;
    strip->v0 = (char)(TEX_SIZE - texture->h);
    texture->strip_index = index;
    texture->h -= h;
    return index;
}

static int alloc_elem(int texture_index, porthw_strip *strip, int w, ushort *ptr)
{
    int index;
    porthw_elem *elem;

    if (free_elem_index != -1) {
        index = free_elem_index;
        free_elem_index = elem_list[index].next_elem;
    } else {
        if (num_elems >= max_elems) {
            int grown = max_elems + (max_elems >> 2);
            porthw_elem *list;

            if (grown > 65535)
                return 0;  // cached_surface is 16 bits
            list = (porthw_elem *)realloc(elem_list, (size_t)grown * sizeof(porthw_elem));
            if (list == NULL)
                return 0;
            elem_list = list;
            max_elems = grown;
        }
        index = num_elems++;
    }
    elem = &elem_list[index];
    elem->next_elem = strip->elem_index;
    elem->u0 = (char)(TEX_SIZE - strip->w);
    elem->v0 = strip->v0;
    elem->texture_index = (uchar)texture_index;
    elem->ptr = ptr;
    elem->flags = 0;
    strip->elem_index = index;
    *ptr = (ushort)index;
    strip->w = (char)(strip->w - w);
    return index;
}

static void update_bits(porthw_elem *elem, PortalLightMap *lt)
{
    porthw_texture *texture = &texture_list[elem->texture_index];

    portsurf_update_bits(texture->bm.bits + elem->v0 * texture->bm.row + elem->u0, texture->bm.row, lt);
    texture->flags |= HWF_UPDATED;
}

static void porthw_alloc_lightmap(PortalLightMap *lt, ushort *ptr)
{
    int texture_index, strip_index = -1, w = lt->w, h = lt->h, e;
    porthw_texture *texture = NULL;

    if (w > TEX_SIZE || h > TEX_SIZE || w <= 0 || h <= 0)
        return;
    h = h < 32 ? (h + 3) & ~3 : (h + 7) & ~7;
    for (texture_index = base_texture; texture_index != -1; texture_index = texture->next_texture) {
        texture = &texture_list[texture_index];
        for (strip_index = texture->strip_index; strip_index != -1; strip_index = strip_list[strip_index].next_strip)
            if (strip_list[strip_index].h == h && strip_list[strip_index].w >= w)
                break;
        if (strip_index != -1)
            break;
        if (texture->h >= h) {
            strip_index = alloc_strip(texture, h);
            break;
        }
    }
    if (texture_index == -1) {
        texture_index = alloc_texture();
        if (texture_index < 0)
            return;
        texture = &texture_list[texture_index];
        strip_index = alloc_strip(texture, h);
    }
    if (strip_index < 0)
        return;
    e = alloc_elem(texture_index, &strip_list[strip_index], w, ptr);
    if (e == 0)
        return;
    update_bits(&elem_list[e], lt);
    elem_list[e].flags = lt->dynamic_light ? HWF_DYNAMIC : 0;
}

// Dromed.exe 0x00554E50
void porthw_start_frame(int frame)
{
    if (elem_list != NULL)
        cur_frame = frame;
}

// Dromed.exe 0x00554E80
void porthw_end_frame(void)
{
    int i;

    for (i = 0; i < num_textures; ++i) {
        porthw_texture *texture = &texture_list[i];

        if (!(texture->flags & HWF_UPDATED))
            continue;
        if (texture->loaded)
            lgd3d_reload_texture(&texture->bm);
        else
            lgd3d_load_texture(&texture->bm);
        texture->loaded = TRUE;
        texture->flags &= ~HWF_UPDATED;
    }
}

// Dromed.exe 0x00554F70
void porthw_init(void)
{
    uchar grey[768];
    int i;

    if (!g_lgd3d || elem_list != NULL)
        return;
    max_elems = 2048;
    max_strips = 384;
    max_textures = 32;
    elem_list = (porthw_elem *)f_malloc((size_t)max_elems * sizeof(porthw_elem));
    strip_list = (porthw_strip *)f_malloc((size_t)max_strips * sizeof(porthw_strip));
    texture_list = (porthw_texture *)f_malloc((size_t)max_textures * sizeof(porthw_texture));
    num_elems = 1;         // element 0 is "none"
    num_strips = num_textures = 0;
    base_texture = free_strip_index = free_elem_index = -1;
    // pt_init_lightmap_pal: light k is grey k.
    for (i = 0; i < 256; ++i)
        grey[i * 3] = grey[i * 3 + 1] = grey[i * 3 + 2] = (uchar)i;
    lgd3d_set_pal_slot(0, 256, grey, LIGHTMAP_SLOT);
    // cached_surface holds surface cache slots until now.
    portal_flush_surfaces();
}

// Dromed.exe 0x00555030
void porthw_shutdown(void)
{
    int i;

    if (elem_list == NULL)
        return;
    for (i = 1; i < num_elems; ++i)
        if (elem_list[i].ptr != NULL && *elem_list[i].ptr == i)
            *elem_list[i].ptr = 0;
    for (i = 0; i < num_textures; ++i) {
        lgd3d_unload_texture(&texture_list[i].bm);
        f_free(texture_list[i].bm.bits);
    }
    f_free(elem_list);
    f_free(strip_list);
    f_free(texture_list);
    elem_list = NULL;
    strip_list = NULL;
    texture_list = NULL;
    num_elems = 1;
    num_strips = num_textures = 0;
    base_texture = free_strip_index = free_elem_index = -1;
}

// Dromed.exe 0x00555130
void porthw_uncache_lightmap(PortalPolyRender *render)
{
    int i = render->cached_surface;

    if (elem_list != NULL && i > 0 && i < num_elems)
        elem_list[i].frame = -1;
}

// Dromed.exe 0x00555160
void porthw_preload_lightmap(PortalPolyRender *render, PortalLightMap *lt)
{
    porthw_elem *elem;

    if (elem_list == NULL)
        return;
    if (render->cached_surface == 0) {
        porthw_alloc_lightmap(lt, &render->cached_surface);
        if (render->cached_surface == 0)
            return;
        elem = &elem_list[render->cached_surface];
    } else {
        elem = &elem_list[render->cached_surface];
        if (lt->dynamic_light || elem->frame == -1 || (elem->flags & HWF_DYNAMIC)) {
            if (lt->dynamic_light)
                elem->flags |= HWF_DYNAMIC;
            else
                elem->flags &= ~HWF_DYNAMIC;
            update_bits(elem, lt);
        }
    }
    texture_list[elem->texture_index].frame = elem->frame = cur_frame;
}

// Dromed.exe 0x00555780. The half texel: lightmap texel k is the light
// at the polygon's k-th lightmap grid point, the texel's centre.
void porthw_get_cached_lightmap(hw_render_info *hw, PortalPolyRender *render, PortalLightMap *lt)
{
    if (elem_list == NULL || render->cached_surface == 0) {
        hw->lm = NULL;
    } else {
        porthw_elem *elem = &elem_list[render->cached_surface];

        hw->lm = &texture_list[elem->texture_index].bm;
        hw->lm_u0 = elem->u0 + 0.5f;
        hw->lm_v0 = elem->v0 + 0.5f;
    }
}
