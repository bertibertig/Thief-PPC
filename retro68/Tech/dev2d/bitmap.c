/* Thief PPC: x:\prj\tech\libsrc\dev2d\bitmap.c (part). */

#include <stddef.h>

#include "grs.h"

/* Dromed.exe 0x005DB700. Device and screen types (0, 6-8, 10, 11) take
   the screen's format in the original; they follow with the display
   device (dispdev). The palette index of flat bitmaps is gdd_pal_index
   (0 until dev2d's palettes are reconstructed). The trailing calls
   (0x005DB820, vMonitor) set flag bits for the screen. */
void gr_init_bitmap(grs_bitmap *bm, unsigned char *bits, int type, unsigned short flags, int w, int h)
{
    int row, size;

    switch (type) {
    case BMT_MONO:
        row = (w + 7) / 8;
        break;
    case BMT_FLAT8:
    case BMT_TLUC8:
        row = w;
        break;
    case BMT_FLAT16:
        row = w * 2;
        break;
    case BMT_FLAT24:
        row = w * 3;
        break;
    default:
        row = 0;
        break;
    }
    bm->bits = bits;
    bm->type = (unsigned char)type;
    bm->flags = flags;
    bm->align = 0;
    bm->w = (short)w;
    bm->h = (short)h;
    bm->row = (unsigned short)row;
    bm->wlog = 0;
    bm->hlog = 0;
    for (size = 2; row > 1 && size <= row; size *= 2)
        ++bm->wlog;
    for (size = 2; h > 1 && size <= h; size *= 2)
        ++bm->hlog;
}
