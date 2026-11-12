// Thief PPC: what lgd3d's modules share. The original's classes cD6Frame
// (device and surfaces), cD6Renderer (scene), cD6States (render states,
// textures) and cD6Primitives (vertex buffers) wrap IDirect3DDevice3; the
// port's modules wrap one RAVE draw context instead, as plain functions.
#ifndef D6__H
#define D6__H

#include <RAVE.h>

#include "lgd3d.h"

// d6Frame.cpp
extern TQAEngine *g_pD6Engine;
extern TQADrawContext *g_pD6Context;       // NULL: lgd3d is not running
extern int g_nD6Width, g_nD6Height;
extern int g_bD6ZBuffer, g_bD6CanCL8;
int D6FrameCreate(lgd3ds_device_info *info);
void D6FrameDestroy(void);
void D6FrameStart(void);
void D6FrameEnd(void);

// d6Sts_s.cpp
void D6StatesInit(void);
void D6StatesTerm(void);
void D6StatesStartFrame(int frame);
// Brings the context's blend mode and texture operation up to date for
// a primitive: textured or not, lit (kd from the vertices) or not.
// Returns the alpha the vertices carry.
float D6StatesApply(int textured, int lit);
extern float g_fD6Colour[3];
int D6StatesTextured(void);

// d6Prim_s.cpp
// z = z1 - w * z2 for a vertex of 1/z w (lgd3d_set_znearfar), z2d/w2d
// the z and w of 2D polygons (lgd3d_set_z).
extern double z_near, z_far, z1, z2, z2d, w2d, zbias;
void D6PrimStartFrame(void);

#endif
