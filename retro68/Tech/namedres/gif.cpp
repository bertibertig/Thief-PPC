// Thief PPC: x:\prj\tech\libsrc\namedres\gif.cpp: GIF images (87a/89a,
// LZW, interlaced or not) into 8-bit grs_bitmaps. Dromed.exe has the
// module (gif.obj) without public symbols; this reader is the port's own
// and only does what the object textures need: the first image, its
// palette, extensions skipped. The file is read whole (the textures are a
// few kilobytes) and parsed field by field (little-endian).

#include "gif.h"

#include <string.h>

static int ReadAll(IStoreStream *stream, uchar **data, long *size)
{
    *size = stream->GetSize();
    if (*size < 13)
        return FALSE;
    *data = (uchar *)f_malloc((size_t)*size);
    if (*data == NULL)
        return FALSE;
    if (stream->GetPos() != 0)
        stream->SetPos(0);
    if (stream->Read(*size, (char *)*data) != *size) {
        f_free(*data);
        return FALSE;
    }
    return TRUE;
}

static int LE16(const uchar *p)
{
    return p[0] | p[1] << 8;
}

// The parts of the file: the global colour table, the first image's
// descriptor and colour table, and where its LZW data start.
struct sGifLayout {
    const uchar *globalColours, *localColours;
    int globalCount, localCount;
    int x, y, w, h, interlaced;
    long data;                  // the LZW minimum code size byte
};

static int Layout(const uchar *d, long size, sGifLayout *g)
{
    long pos = 13;

    if (memcmp(d, "GIF87a", 6) != 0 && memcmp(d, "GIF89a", 6) != 0)
        return FALSE;
    memset(g, 0, sizeof(*g));
    if (d[10] & 0x80) {
        g->globalCount = 2 << (d[10] & 7);
        g->globalColours = d + pos;
        pos += 3 * g->globalCount;
    }
    while (pos < size) {
        if (d[pos] == 0x21) {
            // Extension: label, then sub-blocks up to a zero length.
            pos += 2;
            while (pos < size && d[pos] != 0)
                pos += 1 + d[pos];
            ++pos;
        } else if (d[pos] == 0x2C) {
            if (pos + 10 > size)
                return FALSE;
            g->x = LE16(d + pos + 1);
            g->y = LE16(d + pos + 3);
            g->w = LE16(d + pos + 5);
            g->h = LE16(d + pos + 7);
            g->interlaced = (d[pos + 9] & 0x40) != 0;
            if (d[pos + 9] & 0x80) {
                g->localCount = 2 << (d[pos + 9] & 7);
                g->localColours = d + pos + 10;
            }
            g->data = pos + 10 + 3 * g->localCount;
            return g->data < size && g->w > 0 && g->h > 0;
        } else {
            return FALSE;
        }
    }
    return FALSE;
}

// The LZW stream of the image into w * h pixels in file order.
static int Decode(const uchar *d, long size, long pos, uchar *out, long pixels)
{
    static ushort prefix[4096];
    static uchar suffix[4096], stack[4097];
    int minSize = d[pos++], clear, end, codeSize, next, old = -1, first = 0, code, in, sp;
    ulong bits = 0;
    int nbits = 0, block = 0;
    long n = 0;

    if (minSize < 2 || minSize > 8)
        return FALSE;
    clear = 1 << minSize;
    end = clear + 1;
    codeSize = minSize + 1;
    next = clear + 2;
    for (code = 0; code < clear; ++code) {
        prefix[code] = 0;
        suffix[code] = (uchar)code;
    }
    while (n < pixels) {
        while (nbits < codeSize) {
            if (block == 0) {
                if (pos >= size || d[pos] == 0)
                    return n > 0;
                block = d[pos++];
            }
            if (pos >= size)
                return n > 0;
            bits |= (ulong)d[pos++] << nbits;
            nbits += 8;
            --block;
        }
        code = (int)(bits & ((1u << codeSize) - 1));
        bits >>= codeSize;
        nbits -= codeSize;
        if (code == clear) {
            codeSize = minSize + 1;
            next = clear + 2;
            old = -1;
            continue;
        }
        if (code == end)
            break;
        if (old < 0) {
            if (code >= clear)
                return FALSE;
            out[n++] = (uchar)code;
            old = first = code;
            continue;
        }
        in = code;
        sp = 0;
        if (code >= next) {
            if (code > next)
                return FALSE;
            stack[sp++] = (uchar)first;
            code = old;
        }
        while (code >= clear) {
            stack[sp++] = suffix[code];
            code = prefix[code];
        }
        first = code;
        stack[sp++] = (uchar)code;
        while (sp > 0 && n < pixels)
            out[n++] = stack[--sp];
        if (next < 4096) {
            prefix[next] = (ushort)old;
            suffix[next] = (uchar)first;
            ++next;
            if (next == (1 << codeSize) && codeSize < 12)
                ++codeSize;
        }
        old = in;
    }
    return TRUE;
}

static void CopyPalette(const sGifLayout *g, uchar *palette)
{
    memset(palette, 0, 0x300);
    if (g->localColours)
        memcpy(palette, g->localColours, (size_t)(3 * g->localCount));
    else if (g->globalColours)
        memcpy(palette, g->globalColours, (size_t)(3 * g->globalCount));
}

grs_bitmap *ResGifReadImage(IStoreStream *stream, IResMemOverride *mem, uchar *palette)
{
    uchar *d, *pixels;
    long size;
    sGifLayout g;
    grs_bitmap *bm = NULL;

    if (!ReadAll(stream, &d, &size))
        return NULL;
    if (Layout(d, size, &g)) {
        bm = (grs_bitmap *)mem->Alloc((ulong)(g.w * g.h) + sizeof(grs_bitmap));
        pixels = (uchar *)f_malloc((size_t)(g.w * g.h));
        if (bm && pixels) {
            memset(pixels, 0, (size_t)(g.w * g.h));
            if (Decode(d, size, g.data, pixels, (long)g.w * g.h)) {
                uchar *bits = (uchar *)(bm + 1);

                if (g.interlaced) {
                    // Rows in four passes: every 8th from 0, every 8th
                    // from 4, every 4th from 2, every 2nd from 1.
                    static const int start[4] = { 0, 4, 2, 1 }, step[4] = { 8, 8, 4, 2 };
                    int pass, y, row = 0;

                    for (pass = 0; pass < 4; ++pass)
                        for (y = start[pass]; y < g.h; y += step[pass])
                            memcpy(bits + y * g.w, pixels + (row++) * g.w, (size_t)g.w);
                } else {
                    memcpy(bits, pixels, (size_t)(g.w * g.h));
                }
                gr_init_bitmap(bm, bits, BMT_FLAT8, 0, (short)g.w, (short)g.h);
                if (palette)
                    CopyPalette(&g, palette);
            } else {
                mem->Free(bm);
                bm = NULL;
            }
        } else if (bm) {
            mem->Free(bm);
            bm = NULL;
        }
        if (pixels)
            f_free(pixels);
    }
    f_free(d);
    return bm;
}

void *ResGifReadPalette(IStoreStream *stream, IResMemOverride *mem)
{
    uchar *d, *palette = NULL;
    long size;
    sGifLayout g;

    if (!ReadAll(stream, &d, &size))
        return NULL;
    if (Layout(d, size, &g) && (g.localColours || g.globalColours)) {
        palette = (uchar *)mem->Alloc(0x300);
        if (palette)
            CopyPalette(&g, palette);
    }
    f_free(d);
    return palette;
}
