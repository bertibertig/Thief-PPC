/* Thief PPC: x:\prj\tech\libsrc\dev2d\ipal.c. */
#ifndef IPAL_H
#define IPAL_H

#ifdef __cplusplus
extern "C" {
#endif

/* The inverse palette of an 8:8:8 palette (768 bytes) into ipal (32768
   bytes, index r | g << 5 | b << 10 of the 5-bit components); 0, or -1
   when out of memory. */
int gr_calc_ipal(const unsigned char *pal, unsigned char *ipal);

#ifdef __cplusplus
}
#endif

#endif
