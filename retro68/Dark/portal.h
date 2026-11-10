// Thief PPC: the software portal renderer (portal\portal.c, portdraw.c,
// portsurf.c, portclip.c, portbg.c and the g2 perspective mapper), 16-bit
// screen as thiefref's software mode (game_screen_depth 16).
#ifndef PORTAL_H
#define PORTAL_H

#include "lg.h"
#include "wrdb.h"

// The camera: eye position, angles in degrees (heading 0 = +x, 90 = +y;
// positive pitch looks down).
struct sPortalCamera {
    mxs_vector pos;
    float heading, pitch, bank;
};

// What the last frame did (logged by the game mode).
struct sPortalStats {
    int cells;          // cells drawn
    int polys;          // polygons drawn
    int surfaces;       // lit surfaces built this frame
    int surfaceBytes;   // bytes in the surface cache
    int cell;           // the camera's cell (-1 outside the world)
    int objects;        // objects drawn
};

// The light tables from the game palette (texmem.h) for the screen's
// pixel format; FALSE without a palette.
int portal_render_init(int width, int height, int rgb555);
// Draw the world into a 16-bit picture (pitch in bytes).
void portal_render_scene(const sPortalCamera *camera, ushort *screen, int pitch, sPortalStats *stats);
// Drop all cached surfaces (new mission).
void portal_flush_surfaces(void);
// The objects of the loaded mission (rendobj.cpp): after the world rep,
// the object stand-in and the textures are loaded.
void rendobj_init_mission(void);
void rendobj_free(void);
// The creatures' motions at sim time ms (before each frame).
void rendobj_update(unsigned long ms);

#endif
