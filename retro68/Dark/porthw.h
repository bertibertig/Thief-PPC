// Thief PPC: the lightmaps of the hardware renderer (portal\porthw.c).
#ifndef PORTHW_H
#define PORTHW_H

#include "grs.h"
#include "wrdb.h"

// TRUE while the world is drawn through lgd3d (scrnman.c's g_lgd3d).
extern int g_lgd3d;
extern int g_zbuffer;

// A polygon's lightmap in its atlas texture: the texture and the
// position of the lightmap's first texel centre in it.
struct hw_render_info {
    grs_bitmap *tex;
    grs_bitmap *lm;            // NULL: unlit
    float lm_u0, lm_v0;
    int mip_level;
};

void porthw_init(void);                                      // after lgd3d_init
void porthw_shutdown(void);                                  // before lgd3d_shutdown
void porthw_start_frame(int frame);
// Loads the atlas textures changed since the last frame.
void porthw_end_frame(void);
// The lightmap is rebuilt when next preloaded (an animated light changed).
void porthw_uncache_lightmap(PortalPolyRender *render);
// Puts the polygon's lightmap into an atlas (once) and marks it used.
void porthw_preload_lightmap(PortalPolyRender *render, PortalLightMap *lt);
void porthw_get_cached_lightmap(hw_render_info *hw, PortalPolyRender *render, PortalLightMap *lt);

#endif
