// Thief PPC: render.cpp (part): the 8-bit colour tables of the software
// renderer.
//
// The game mode of the software renderer is 8 bits through the game
// palette (DARKPAL in palette slot 0), whatever game_screen_depth says;
// palmgr_update_pal_slot (palmgr.c 0x0042F9D0) sends only slot 0 to the
// screen then, so every texture's texels are DARKPAL indices. Light,
// water and translucency are rows of one 256 x 256 table of palette
// indices (g_tluc): row x, column y is colour y seen through x. The port
// draws into a 16-bit screen; portsurf.cpp turns the rows into 16-bit
// colours, which gives the 8-bit game's pixels.

#include "render.h"

#include <string.h>

#include "h2ocolor.h"
#include "ipal.h"
#include "portal.h"
#include "pt_clut.h"

uchar g_tluc[256][256];       // Dromed.exe 0x007BC3B0
uchar *grd_light_table;       // 0x00FFB2D8: row 128 of g_tluc
uchar *g2pt_tluc_table;

static uchar s_aPalette[768];
static uchar s_aInverse[32768];

// Dromed.exe 0x0043F690. Bank i's 16 rows start at row (12 + i) * 16.
int GetWaterBankClut(int bank)
{
    return (bank + 12) * 16;
}

// Dromed.exe 0x0043F550: colour a mixed with (r, g, b) by weight (16.16),
// the nearest palette entry through the inverse palette
// (shade_using_ipal, 0x006AE090, is TRUE; its other path searches the
// palette with ShadClosestCol).
uchar compute_color_mix(int a, int r, int g, int b, long weight)
{
    const uchar *c = s_aPalette + a * 3;
    long keep = 0x10000 - weight;

    return s_aInverse[((c[0] * keep + weight * r) >> 19 & 0x1F) | ((c[1] * keep + weight * g) >> 14 & 0x3E0) |
                      ((c[2] * keep + weight * b) >> 9 & 0x7C00)];
}

// Dromed.exe 0x0043F740: identity rows, the 4 water banks (16 rows each,
// 1/3 up to 23/24 of the way to the bank's colour), the 16 light rows
// from 128 (row 128 + k darkened by (16 - k) / 16) and 8 bright rows
// from 144 (row 144 + k brightened by k / 16).
static void build_tluc_table(uchar tluc[256][256])
{
    int x, y, bank, k;

    for (x = 0; x < 256; ++x)
        memset(tluc[x], x, 256);
    for (y = 0; y < 256; ++y)
        tluc[0][y] = (uchar)y;
    for (bank = 0; bank < 4; ++bank) {
        const uchar *rgb = GetWaterColorForBank(bank);
        int row = GetWaterBankClut(bank);

        for (k = 0; k < 16; ++k)
            for (y = 0; y < 256; ++y)
                tluc[row + k][y] = compute_color_mix(y, rgb[0], rgb[1], rgb[2], k * 0x2000L / 3 + 0x5555);
    }
    for (k = 0; k < 16; ++k)
        for (y = 0; y < 256; ++y)
            tluc[128 + k][y] = compute_color_mix(y, 0, 0, 0, 0x10000L - k * 0x1000L);
    for (k = 0; k < 8; ++k)
        for (y = 0; y < 256; ++y)
            tluc[144 + k][y] = compute_color_mix(y, 255, 255, 255, k * 0x1000L);
}

// Dromed.exe 0x0043F6C0, through RendererPalChange (0x0043F2C0) once the
// game palette is in slot 0. Clut ids 192..255 are the rows of the
// same number (the water banks among them); only water hazes, through
// bank 0's rows.
int init_color_tables(const uchar *palette)
{
    int i;

    memcpy(s_aPalette, palette, sizeof(s_aPalette));
    // palmgr_get_ipal(0): slot 0's inverse palette (calc_ipal).
    if (gr_calc_ipal(s_aPalette, s_aInverse) != 0)
        return FALSE;
    build_tluc_table(g_tluc);
    for (i = 192; i < 256; ++i)
        pt_clut_list[i] = g_tluc[i];
    memset(pt_medium_haze_clut, 0, sizeof(pt_medium_haze_clut));
    memset(pt_medium_exit_clut, 0, sizeof(pt_medium_exit_clut));
    memset(pt_medium_entry_clut, 0, sizeof(pt_medium_entry_clut));
    grd_light_table = g_tluc[128];
    g2pt_tluc_table = g_tluc[0];
    pt_medium_haze_clut[MEDIA_WATER] = (uchar)GetWaterBankClut(0);
    return TRUE;
}
