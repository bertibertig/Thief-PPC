// Thief PPC: the terrain textures of a mission (render\texmem.c,
// family.c, texsave.cpp): the TXLIST chunk names each texture id's
// family and file, the textures come from res\fam.crf (PCX, drawn with
// their family's palette), the FAMILY chunk names the sky.
#ifndef TEXMEM_H
#define TEXMEM_H

#include "lg.h"
#include "grs.h"

struct ITagFile;
class cZipStorage;

// Mip levels of a texture: level 0 is the file, each next one half the
// size, down to 4 texels on the short side (w == 0 ends the list, as
// the renderer's texture[1].w == 0 test expects).
#define TEXMEM_MAX_MIPS 6

// The reserved ids of the polygons (darklimit.h): water surfaces, sky.
#define WATERIN_IDX 247
#define WATEROUT_IDX 248
#define BACKHACK_IDX 249

// The faces of the sky box (<sky>N/E/S/W/T/B.pcx in fam\sky).
enum { SKY_NORTH, SKY_EAST, SKY_SOUTH, SKY_WEST, SKY_TOP, SKY_BOTTOM, SKY_FACES };

// The game palette (768 bytes, 8 bits per component), NULL before
// TexmemLoadPalette.
const uchar *TexmemPalette(void);
int TexmemLoadPalette(cZipStorage *pal);

// The palettes the textures are drawn with (palmgr slots): each family's
// "full" palette (fam\<family>\full.pcx, _fam_palette_check and
// texmemSetPalette), the sky's "<sky>p" or "full"; equal palettes share a
// slot. A texture's grs_bitmap.align is its slot.
#define TEXMEM_MAX_SLOTS 8
int TexmemSlotCount(void);
const uchar *TexmemSlotPalette(int slot);

// The slot of the game palette (DARKPAL), -1 before TexmemLoadPalette;
// the object textures are drawn with it.
int TexmemGameSlot(void);
// The slot's inverse palette: RGB 5:5:5 -> nearest index (not 0).
const uchar *TexmemSlotInverse(int slot);
// Mip levels of an 8-bit bitmap in a slot's palette (one block for
// f_free, like TexmemGet's), NULL unless both sides are powers of two
// of at least 4.
grs_bitmap *TexmemMakeMips(const grs_bitmap *source, int slot);

// TXLIST and FAMILY of an open mission, textures from fam.crf; TRUE when
// the texture list was read (missing files are logged and left empty).
int TexmemLoadMission(ITagFile *file, cZipStorage *fam);
void TexmemFree(void);

// The mip levels of a texture id, NULL when it has none (the renderer
// draws the sky there, like make_texture_map's NULL).
grs_bitmap *TexmemGet(int id);
// The same for the hardware renderer: a water texture's "waterhw"
// version where the mission has one.
grs_bitmap *TexmemGetHw(int id);
// The texture is of a water family (family_texture_is_water).
int TexmemIsWater(int id);
// A face of the mission's sky box, NULL when not loaded.
grs_bitmap *TexmemSky(int face);

#endif
