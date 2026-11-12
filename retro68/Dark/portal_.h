// Thief PPC: what the parts of the software portal renderer share
// (portal.cpp: traversal and clip regions, portdraw.cpp: polygons and the
// mapper, portsurf.cpp: light tables and the surface cache).
#ifndef PORTAL__H
#define PORTAL__H

#include "portal.h"
#include "grs.h"
#include "pt_clut.h"

// A clip region (portclip.c): an octagon, the bounds of x, y, x+y and
// x-y in screen pixels.
struct sPortalClip {
    float lo[4], hi[4];
};

// A point in camera space (x right, y down, z forward) and on the screen.
struct sPortalPoint {
    float x, y, z;
    float sx, sy;
};

#define PORTAL_MAX_VERTS 64

// Polygon flags (wrdb.h).
#define PORTAL_BLOCKS_VISION_FLAG 1
#define RENDER_DOESNT_LIGHT 4

// The frame's camera (portal.cpp).
extern mxs_vector portal_camera_loc;
extern float portal_cx, portal_cy, portal_focal;
extern int portal_width, portal_height;
extern ushort *portal_screen;
extern int portal_screen_row;      // in pixels
extern int portal_rgb555;          // the screen is 5:5:5 (else 5:6:5)
extern sPortalStats portal_stats;
extern ulong portal_frame;

void portal_to_camera(const mxs_vector *world, sPortalPoint *point);
void portal_dir_to_camera(const mxs_vector *world, mxs_vector *camera);

// portdraw.cpp: the polygons of one cell, back to front, seen through
// the cluts of clut and the cell's own haze.
void draw_region(int cell, const sPortalPoint *points, const sPortalClip *clip, ClutChain *clut);
// The clut id offset for a distance through water (fixed in 1.37).
int compute_water_clut(void);
// Near-plane clip of a camera-space polygon, then projection; returns
// the vertex count (0: nothing in front of the camera).
int portal_clip_near(int n, const sPortalPoint *in, sPortalPoint *out);
void portal_mip_setup(void);
// A model polygon (rendobj.cpp): camera-space vertices with light (0..1)
// and texture coordinates (1.0 = the texture's size), drawn through the
// game palette's light table with the texture's mip levels, or solid in
// colour when texture is NULL; clipped to the near plane and clip.
struct sPortalModelVertex {
    float x, y, z;
    float u, v;
    float i;
};
void portal_draw_model_poly(int n, const sPortalModelVertex *v, grs_bitmap *texture, int colour,
                            const sPortalClip *clip);

// rendobj.cpp: the objects to draw, each in the cells it reaches.
int rendobj_count(void);
const short *rendobj_cells(int i, int *count);
float rendobj_distance2(int i);
void rendobj_render(int i, const sPortalClip *clip);

// portsurf.cpp
// The light rows of grd_light_table (render.h: 16 dark, 8 bright) as
// 16-bit colours of the game palette, light row x palette index; and the
// game palette itself, for unlit polygons.
#define PORTAL_LIGHT_ROWS 24
typedef ushort tPortalLtab[PORTAL_LIGHT_ROWS][256];
extern tPortalLtab portal_ltab;
extern ushort portal_unlit[256];
struct sPortalSurface {
    ushort *bits;
    short w, h;
    short mip;
    ulong frame;
    ulong clut;         // serial of the clut it was built through, 0 none
};
// A clut (g2pt_clut) in 16 bits: the game palette's colours and the
// light rows seen through it.
struct sPortalClut16 {
    uchar clut[256];
    ulong serial;
    ushort unlit[256];
    tPortalLtab ltab;
};
// The clut draw_region draws its cell (and the cell's objects) through,
// NULL for none.
extern const sPortalClut16 *portal_cur_clut;
void portal_set_clut(const uchar *clut);
// The lit surface of a polygon at a mip level, NULL when it does not fit
// the cache (the original then draws the raw texture).
sPortalSurface *get_cached_surface(PortalPolyRender *render, PortalLightMap *lt, grs_bitmap *texture, int mip);
void portal_surface_frame(void);
// The cell draw_region is drawing: its anim_light_index_list.
extern const ushort *portal_cur_anim_light_index_list;
// Frees the polygon's surface, rebuilt when next drawn.
void uncache_surface(PortalPolyRender *render);
void portsurf_update_bits(uchar *bits, int row, PortalLightMap *lt);

// portdraw.cpp
#define PORTAL_NEAR_Z 0.1f
int portal_compute_mip(const PortalPolyRender *render, const PortalPlane *plane);
// The sky box (portbg.c background_cube): face f's texture and its
// mapping, the corner where u = v = 0 and the edges u and v run along
// (directions from the camera, world axes); FALSE without the face.
int portal_sky_face(int f, grs_bitmap **texture, mxs_vector corners[4], mxs_vector *origin, mxs_vector *u,
                    mxs_vector *v);

// ptdrawhw.cpp: the hardware renderer's cell and model polygon.
void portal_preload_lightmaps(int cell);
// The water surfaces draw_region_lgd3d queued.
void portal_render_water_polys(void);
// The tint over the picture when the camera's cell is water.
void portal_render_water_overlay(int cell);
void draw_region_lgd3d(int cell, const sPortalPoint *points, const sPortalClip *clip);
void portal_draw_model_poly_lgd3d(int n, const sPortalModelVertex *v, grs_bitmap *texture, int colour,
                                  const sPortalClip *clip);

#endif
