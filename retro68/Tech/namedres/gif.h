// Thief PPC: x:\prj\tech\libsrc\namedres\gif: GIF image resources (the
// object textures in obj.crf\txt and mesh.crf\txt).
#ifndef GIF_H
#define GIF_H

#include "grs.h"
#include "storeapi.h"

// The first image of a GIF as an 8-bit bitmap, one block from mem (the
// grs_bitmap followed by its pixels), NULL when the file is broken; with
// palette, also its 768-byte RGB palette as ResGifReadPalette's (zip
// streams cannot be read twice).
grs_bitmap *ResGifReadImage(IStoreStream *stream, IResMemOverride *mem, uchar *palette = NULL);
// Its 768-byte RGB palette (the global colour table, or the image's own),
// unused entries zero.
void *ResGifReadPalette(IStoreStream *stream, IResMemOverride *mem);

#endif
