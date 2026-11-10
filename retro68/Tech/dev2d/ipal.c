/* Thief PPC: x:\prj\tech\libsrc\dev2d\ipal.c.

   The inverse palette: for every 15-bit colour the palette index nearest
   to the centre of its cell. The original fills it with the incremental
   inverse colormap search (Spencer W. Thomas, "Efficient Inverse Color
   Map Computation", Graphics Gems II), colour by colour: each colour
   walks out from its own cell and takes the cells it is nearer to than
   every earlier colour (squared distances, the first colour wins ties).
   The walk stops a row as soon as it leaves the colour's region and
   narrows the rows by the last ones' extent (min/max tracking, here
   with prevmax starting at 0 and prevmin at colormax), so a few cells
   end up with a colour that is not the very nearest (15 of 32768 for
   DARKPAL); the port follows the walk exactly to get the same table. */

#include <stdlib.h>

#include "ipal.h"

/* The walk's state (the original keeps it in statics, 0x00A7C1CC..). */
typedef struct {
    int colormax, xsqr, gstride, rstride;
    unsigned char index;
    /* The colour's own cell: distance, increments, pointers. */
    int rcolor, gcolor, bcolor;
    long cdist, crinc, cginc, cbinc;
    unsigned long *cdp;
    unsigned char *crgbp;
    /* Red loop: where the green loop starts the next row. */
    long rdist;
    unsigned long *rdp;
    unsigned char *rrgbp;
    /* Green loop. */
    int ghere, gmin, gmax, gprevmin, gprevmax;
    long ginc, gdist;
    unsigned long *gdp;
    unsigned char *grgbp;
    /* Blue loop. */
    int bhere, bmin, bmax, bprevmin, bprevmax;
    long binc;
} sInvCmap;

/* Dromed.exe 0x005DC850: one row of blue cells; TRUE when the colour
   took any. */
static int blue_loop(sInvCmap *s, int restart)
{
    long txsqr = s->xsqr * 2, bxx, bdist;
    unsigned long *dp;
    unsigned char *rgbp;
    int b, detect = 0, thismin, thismax;

    if (restart) {
        s->bhere = s->bcolor;
        s->binc = s->cbinc;
        s->bmin = 0;
        s->bmax = s->colormax - 1;
        s->bprevmin = s->colormax;
        s->bprevmax = 0;
    }
    thismin = s->bmin;
    thismax = s->bmax;
    // Up from here: the first cell this colour is nearer to moves here.
    bxx = s->binc;
    bdist = s->gdist;
    dp = s->gdp;
    rgbp = s->grgbp;
    for (b = s->bhere; b <= s->bmax; ++b) {
        if (*dp > (unsigned long)bdist) {
            if (b > s->bhere) {
                s->bhere = b;
                s->gdp = dp;
                s->gdist = bdist;
                s->binc = bxx;
                s->grgbp = rgbp;
                thismin = b;
            }
            detect = 1;
            break;
        }
        ++dp;
        ++rgbp;
        bdist += bxx;
        bxx += txsqr;
    }
    for (; b <= thismax; ++b) {
        if (*dp <= (unsigned long)bdist) {
            thismax = b - 1;
            break;
        }
        *dp++ = (unsigned long)bdist;
        *rgbp++ = s->index;
        bdist += bxx;
        bxx += txsqr;
    }
    // Down from here - 1 (searched only when the way up found nothing).
    b = s->bhere - 1;
    bxx = s->binc - txsqr;
    bdist = s->gdist - bxx;
    dp = s->gdp - 1;
    rgbp = s->grgbp - 1;
    if (!detect)
        for (; b >= s->bmin; --b) {
            if (*dp > (unsigned long)bdist) {
                detect = 1;
                s->bhere = b;
                s->gdp = dp;
                s->gdist = bdist;
                s->binc = bxx;
                s->grgbp = rgbp;
                thismax = b;
                break;
            }
            bxx -= txsqr;
            --dp;
            --rgbp;
            bdist -= bxx;
        }
    for (; b >= s->bmin; --b) {
        if (*dp <= (unsigned long)bdist) {
            thismin = b + 1;
            break;
        }
        *dp-- = (unsigned long)bdist;
        *rgbp-- = s->index;
        bxx -= txsqr;
        bdist -= bxx;
    }
    if (detect) {
        if (thismax < s->bprevmax)
            s->bmax = thismax;
        if (thismin > s->bprevmin)
            s->bmin = thismin;
        s->bprevmax = thismax;
        s->bprevmin = thismin;
    }
    return detect;
}

/* Dromed.exe 0x005DC520: one plane of green rows. */
static int green_loop(sInvCmap *s, int restart)
{
    long txsqr = s->xsqr * 2, gxx, gcdist;
    unsigned long *gcdp;
    unsigned char *gcrgbp;
    int g, detect = 0, first = 1, thismin, thismax;

    if (restart) {
        s->ghere = s->gcolor;
        s->ginc = s->cginc;
        s->gmin = 0;
        s->gmax = s->colormax - 1;
        s->gprevmin = s->colormax;
        s->gprevmax = 0;
    }
    thismin = s->gmin;
    thismax = s->gmax;
    // Up from here; the blue loop moves gdp/gdist/grgbp to its own here,
    // the copies (gc*) keep the row's start for the red loop.
    gxx = s->ginc;
    s->gdist = gcdist = s->rdist;
    s->gdp = gcdp = s->rdp;
    s->grgbp = gcrgbp = s->rrgbp;
    for (g = s->ghere; g <= s->gmax; ++g, first = 0) {
        if (blue_loop(s, first)) {
            if (!detect) {
                if (g > s->ghere) {
                    s->ghere = g;
                    s->rdp = gcdp;
                    s->rrgbp = gcrgbp;
                    s->rdist = gcdist;
                    s->ginc = gxx;
                    thismin = g;
                }
                detect = 1;
            }
        } else if (detect) {
            thismax = g - 1;
            break;
        }
        s->gdp += s->gstride;
        gcdp += s->gstride;
        s->grgbp += s->gstride;
        gcrgbp += s->gstride;
        s->gdist += gxx;
        gcdist += gxx;
        gxx += txsqr;
    }
    // Down from here - 1.
    gxx = s->ginc - txsqr;
    s->gdist = gcdist = s->rdist - gxx;
    s->gdp = gcdp = s->rdp - s->gstride;
    s->grgbp = gcrgbp = s->rrgbp - s->gstride;
    for (g = s->ghere - 1, first = 1; g >= s->gmin; --g, first = 0) {
        if (blue_loop(s, first)) {
            if (!detect) {
                s->ghere = g;
                s->rdp = gcdp;
                s->rrgbp = gcrgbp;
                s->rdist = gcdist;
                s->ginc = gxx;
                thismax = g;
                detect = 1;
            }
        } else if (detect) {
            thismin = g + 1;
            break;
        }
        gxx -= txsqr;
        s->gdp -= s->gstride;
        gcdp -= s->gstride;
        s->grgbp -= s->gstride;
        gcrgbp -= s->gstride;
        s->gdist -= gxx;
        gcdist -= gxx;
    }
    if (detect) {
        if (thismax < s->gprevmax)
            s->gmax = thismax;
        if (thismin > s->gprevmin)
            s->gmin = thismin;
        s->gprevmax = thismax;
        s->gprevmin = thismin;
    }
    return detect;
}

/* Dromed.exe 0x005DC370: the red planes, up from the colour's own, then
   down. */
static int red_loop(sInvCmap *s)
{
    long txsqr = s->xsqr * 2, rxx;
    int r, detect = 0, first = 1;

    rxx = s->crinc;
    s->rdist = s->cdist;
    s->rdp = s->cdp;
    s->rrgbp = s->crgbp;
    for (r = s->rcolor; r < s->colormax; ++r, first = 0) {
        if (green_loop(s, first))
            detect = 1;
        else if (detect)
            break;
        s->rdp += s->rstride;
        s->rrgbp += s->rstride;
        s->rdist += rxx;
        rxx += txsqr;
    }
    rxx = s->crinc - txsqr;
    s->rdist = s->cdist - rxx;
    s->rdp = s->cdp - s->rstride;
    s->rrgbp = s->crgbp - s->rstride;
    for (r = s->rcolor - 1, first = 1; r >= 0; --r, first = 0) {
        if (green_loop(s, first))
            detect = 1;
        else if (detect)
            break;
        s->rdp -= s->rstride;
        s->rrgbp -= s->rstride;
        rxx -= txsqr;
        s->rdist -= rxx;
    }
    return detect;
}

/* Dromed.exe 0x005DC170 (inv_cmap): colours colormap[0..2][0..colors-1]
   (the first channel is the most significant one of an index), bits per
   channel, dist_buf one long per cell. */
static void inv_cmap(int colors, unsigned char *colormap[3], int bits, unsigned long *dist_buf,
                     unsigned char *rgbmap)
{
    sInvCmap s;
    int nbits = 8 - bits, x = 1 << nbits, i, n;
    long d0, d1, d2;

    s.colormax = 1 << bits;
    s.xsqr = 1 << (2 * nbits);
    s.gstride = s.colormax;
    s.rstride = s.colormax * s.colormax;
    n = s.colormax * s.colormax * s.colormax;
    for (i = 0; i < n; ++i)
        dist_buf[i] = ~0UL;
    for (i = 0; i < colors; ++i) {
        int c0 = colormap[0][i], c1 = colormap[1][i], c2 = colormap[2][i], cell;

        s.index = (unsigned char)i;
        s.rcolor = c0 >> nbits;
        s.gcolor = c1 >> nbits;
        s.bcolor = c2 >> nbits;
        d0 = c0 - x * s.rcolor - x / 2;
        d1 = c1 - x * s.gcolor - x / 2;
        d2 = c2 - x * s.bcolor - x / 2;
        s.cdist = d0 * d0 + d1 * d1 + d2 * d2;
        s.crinc = 2L * ((s.rcolor + 1) * s.xsqr - c0 * x);
        s.cginc = 2L * ((s.gcolor + 1) * s.xsqr - c1 * x);
        s.cbinc = 2L * ((s.bcolor + 1) * s.xsqr - c2 * x);
        cell = s.rcolor * s.rstride + s.gcolor * s.gstride + s.bcolor;
        s.cdp = dist_buf + cell;
        s.crgbp = rgbmap + cell;
        red_loop(&s);
    }
}

/* Dromed.exe 0x005DC0A0, with calc_ipal's packing (palmgr.c 0x0042F970)
   folded in: the original takes the colours packed as b:g:r; here the
   8:8:8 palette. ipal is indexed r | g << 5 | b << 10. */
int gr_calc_ipal(const unsigned char *pal, unsigned char *ipal)
{
    unsigned char *channels = (unsigned char *)malloc(3 * 256), *colormap[3];
    unsigned long *dist = (unsigned long *)malloc(32768 * sizeof(unsigned long));
    int i;

    if (channels == NULL || dist == NULL) {
        free(channels);
        free(dist);
        return -1;
    }
    for (i = 0; i < 256; ++i) {
        channels[i] = pal[i * 3 + 2];
        channels[256 + i] = pal[i * 3 + 1];
        channels[512 + i] = pal[i * 3];
    }
    colormap[0] = channels;
    colormap[1] = channels + 256;
    colormap[2] = channels + 512;
    inv_cmap(256, colormap, 5, dist, ipal);
    free(dist);
    free(channels);
    return 0;
}
