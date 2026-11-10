// Thief PPC: render.cpp (part): the 8-bit colour tables.
#ifndef RENDER_H
#define RENDER_H

#include "lg.h"

// Row x, column y: palette colour y seen through x (water banks from
// row 192, light rows 128..151, identity rows elsewhere).
extern uchar g_tluc[256][256];
// g_tluc[128]: light row k (0..15 dark, 16..23 bright) at k * 256.
extern uchar *grd_light_table;
extern uchar *g2pt_tluc_table;

int GetWaterBankClut(int bank);
uchar compute_color_mix(int a, int r, int g, int b, long weight);
// The tables for a game palette (768 bytes, 8:8:8); FALSE when out of
// memory.
int init_color_tables(const uchar *palette);

#endif
