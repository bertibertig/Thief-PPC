// Thief PPC: x:\prj\tech\libsrc\namedres\pcx: PCX image resources.
#ifndef PCX_H
#define PCX_H

#include "storeapi.h"
#include "grs.h"

// The fields of the 128-byte file header the reader checks.
struct PCXHEAD {
    uchar manufacturer;     // +0x00 (10)
    uchar version;          // +0x01 (5)
    uchar encoding;         // +0x02 (1, run-length)
    uchar bitsPerPixel;     // +0x03 (8 per plane)
    short xmin, ymin;       // +0x04
    short xmax, ymax;       // +0x08
    uchar planes;           // +0x41 (1 or 3)
    short bytesPerLine;     // +0x42 per plane
};

uchar PcxReadHeader(IStoreStream *stream, PCXHEAD *head);
uchar PcxReadRow(IStoreStream *stream, uchar *to, short bytes);
uchar PcxReadBody(IStoreStream *stream, uchar *bits, uchar type, short w, short h, ushort row,
                  ushort bytesPerLine);
grs_bitmap *ResPcxReadImage(IStoreStream *stream, IResMemOverride *mem);
void *ResPcxReadPalette(IStoreStream *stream, IResMemOverride *mem);

#endif
