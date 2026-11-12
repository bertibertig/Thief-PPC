// Thief PPC: lgd3d, the hardware rasterizer library
// (x:\prj\tech\libsrc\lgd3d). The original draws screen-space fans
// through Direct3D 6 (D3DTLVERTEX, DrawPrimitive); the port keeps the
// interface and draws through QuickDraw 3D RAVE (docs/plan.md "3D API").
// Only what the port's renderer calls is here; the D3D-only entries
// (device enumeration, indexed primitives, multi-texturing) are left out.
#ifndef LGD3D_H
#define LGD3D_H

#include "lg.h"
#include "grs.h"
#include "r3ds.h"

// lgd3ds_device_info.flags as scrnman.c's ScrnInit3d (0x0044A320)
// uses them in 1.37.
#define LGD3DF_ZBUFFER 0x00000001L          // asked for, and kept when there is one
#define LGD3DF_SPEW 0x00000002L             // lgd3d_spew: log the device
#define LGD3DF_MULTI_TEXTURING 0x00000010L  // lightmaps in one pass (never on RAVE)
#define LGD3DF_OK 0x00000080L               // set by ScrnInit3d before the init and required after it

struct lgd3ds_device_info {
    ulong flags;
    // Port: the size of the picture (the original takes it from the
    // display device's mode).
    int width, height;
};

// lgd3d_blend_multiply modes: source factor in bits 0-1, destination
// factor in bits 2-3 (cD6States::SetAlphaModulateHack 0x006204B0: table
// 0x007A2478 = ZERO, ONE, SRCCOLOR, DESTCOLOR).
enum {
    BLEND_SRC_ZERO = 0, BLEND_SRC_ONE = 1, BLEND_SRC_SRC = 2, BLEND_SRC_DEST = 3,
    BLEND_DEST_ZERO = 0, BLEND_DEST_ONE = 4, BLEND_DEST_SRC = 8, BLEND_DEST_DEST = 12
};

// Dromed.exe 0x0061CFB0; FALSE when there is no usable RAVE engine (the
// game then stays in software, as on a PC without Direct3D).
int lgd3d_init(lgd3ds_device_info *info);
void lgd3d_shutdown(void);                                   // 0x0061D040
void lgd3d_start_frame(int frame);                           // 0x0061D080
void lgd3d_end_frame(void);                                  // 0x0061D0A0
void lgd3d_clear(int colour);                                // 0x0061D850, palette index

void lgd3d_set_znearfar(double znear, double zfar);          // 0x0061D350
void lgd3d_set_zwrite(int on);                              // 0x0061D310
void lgd3d_set_zcompare(int on);                            // 0x0061D330
void lgd3d_set_z(float z);                                   // 0x0061D580, for 2D polygons
void lgd3d_set_alpha(float alpha);                           // 0x0061D4B0
void lgd3d_set_blend(int on);                               // 0x0061D4D0
void lgd3d_blend_multiply(int mode);                         // 0x0061D4F0
void lgd3d_blend_normal(void);                               // 0x0061D540
void lgd3d_set_chromakey(int red, int green, int blue);      // 0x0061D800

// Palette slot slot's 256 colours (8:8:8) for the textures whose
// grs_bitmap.align names it (0x0061D3B0; the port always sets whole slots).
void lgd3d_set_pal_slot(uint start, uint n, const uchar *pal, int slot);
// 256 ARGB 4:4:4:4 colours for the 8-bit textures set while blending is
// on (0x0061D830; the water surfaces), NULL for none.
void lgd3d_set_alpha_pal(const ushort *pal);
void lgd3d_enable_palette(void);                             // 0x0061D640: 8-bit textures stay palettized
void lgd3d_disable_palette(void);                            // 0x0061D620: converted to 16 bits

// The texture manager (g_tmgr): a bitmap is loaded when first set.
void lgd3d_set_texture(grs_bitmap *bm);
void lgd3d_load_texture(grs_bitmap *bm);
void lgd3d_unload_texture(grs_bitmap *bm);
void lgd3d_reload_texture(grs_bitmap *bm);

// Fans of screen points. Textured: grp.u/v in texture sizes, grp.w = 1/z.
int lgd3d_trifan(int n, r3s_phandle *vlist);                 // 0x0061D6B0, unlit
int lgd3d_lit_trifan(int n, r3s_phandle *vlist);             // 0x0061D6D0, grp.i 0..1
// Solid in the colour lgd3d_set_colour gave (the original takes it from
// the canvas' fill colour, cD6States::get_color 0x00620970).
int lgd3d_poly(int n, r3s_phandle *vlist);                   // 0x0061D6F0
int lgd3d_spoly(int n, r3s_phandle *vlist);                  // 0x0061D710, shaded by grp.i
void lgd3d_set_colour(int red, int green, int blue);         // port

// Port: the finished frame (before lgd3d_end_frame) copied out of the
// engine's draw buffer as 16-bit pixels, for screenshots; FALSE when the
// engine gives no access.
int lgd3d_read_frame(ushort *pixels, int pitch, int rgb555);
// Port: counters of the current frame.
struct lgd3ds_stats {
    int triangles, textureSwitches, texturesLoaded, textureBytes;
};
extern lgd3ds_stats lgd3d_stats;
// Port, for tests: what happens before the blending changes: 0 QAFlush
// (needed on the ATI engine), 1 QASync, 2 nothing.
extern int lgd3d_sync_mode;

#endif
