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

// The clut ids (pt_clut.h) of the media (port.h): entry and exit are
// simulated translucent surfaces, haze a medium seen through, from
// haze_clut on by distance. The motion haze cluts (by cell
// motion_index) come before the medium's when set.
extern uchar pt_medium_entry_clut[256];
extern uchar pt_medium_exit_clut[256];
extern uchar pt_medium_haze_clut[256];
extern uchar pt_motion_haze_clut[256];
#define MEDIA_WATER 2

// The light tables from the game palette (texmem.h) for the screen's
// pixel format; FALSE without a palette.
int portal_render_init(int width, int height, int rgb555);
// Draw the world into a 16-bit picture (pitch in bytes). In hardware
// mode (portal_lgd3d_init) the picture goes to the screen through lgd3d;
// screen may be NULL, else the finished picture is also copied into it
// (slow: screenshots).
// Port: test modes of the hardware renderer (script command hwdebug N):
// 1 objects unlit, 2 objects' full-size textures only, 4 objects without
// the z compare, 8 log the objects' light, 16 no lightmaps; 256 QASync,
// 512 nothing instead of QAFlush before a blend change (lgd3d_sync_mode).
extern int portal_hw_debug;
int portal_lgd3d_init(int width, int height, int zbuffer);
void portal_lgd3d_term(void);
void portal_render_scene(const sPortalCamera *camera, ushort *screen, int pitch, sPortalStats *stats);
// Drop all cached surfaces (new mission).
void portal_flush_surfaces(void);
// The objects of the loaded mission (rendobj.cpp): after the world rep,
// the object stand-in and the textures are loaded.
void rendobj_init_mission(void);
void rendobj_free(void);
// The creatures' motions at sim time ms (before each frame).
void rendobj_update(unsigned long ms);
// A drawn object moved (its stand-in entry has the new position): posed
// again, its box and cells anew.
void rendobj_object_moved(long obj);

#endif
