/* Thief PPC: the bitmap and canvas types of x:\prj\tech\libsrc\dev2d
 * (the LG 2D library). Layout as in Dromed.exe (gr_init_bitmap 0x005DB700);
 * C structures, never read from disk as a block. */
#ifndef GRS_H
#define GRS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Bitmap types (grs_bitmap.type). */
enum {
    BMT_DEVICE = 0,
    BMT_MONO = 1,
    BMT_FLAT8 = 2,
    BMT_FLAT16 = 3,
    BMT_FLAT24 = 5,
    BMT_TLUC8 = 9,
    BMT_SCREEN = 11  /* the screen's flat type */
};

/* Bitmap flags (grs_bitmap.flags). */
#define BMF_TRANS 1         /* index 0 is transparent */

typedef struct grs_bitmap {
    unsigned char *bits;    /* +0x00 */
    unsigned char type;     /* +0x04 BMT_xxx */
    unsigned char align;    /* +0x05 palette index for BMT_FLAT8 */
    unsigned short flags;   /* +0x06 */
    short w;                /* +0x08 */
    short h;                /* +0x0A */
    unsigned short row;     /* +0x0C bytes per row */
    unsigned char wlog;     /* +0x0E */
    unsigned char hlog;     /* +0x0F */
} grs_bitmap;

void gr_init_bitmap(grs_bitmap *bm, unsigned char *bits, int type, unsigned short flags, int w, int h);

#ifdef __cplusplus
}
#endif

#endif
