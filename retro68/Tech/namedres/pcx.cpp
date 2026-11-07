// Thief PPC: x:\prj\tech\libsrc\namedres\pcx.cpp: ZSoft PCX images (8-bit
// with a 256-colour palette at the end, or 24-bit in three planes) into
// grs_bitmaps. The 128-byte header is read field by field (little-endian).

#include "pcx.h"

#define PCX_BUFFER_SIZE 0x1000

// The decoder's read buffer (Dromed.exe 0x00AA670C, position 0x00AA6708).
static uchar *s_pPcxBuffer;
static ushort s_nPcxBufferPos;

static short ReadLE16(const uchar *bytes)
{
    return (short)(bytes[0] | (bytes[1] << 8));
}

// Dromed.exe 0x00649540
uchar PcxReadHeader(IStoreStream *stream, PCXHEAD *head)
{
    uchar raw[0x80];

    stream->SetPos(0);
    stream->Read(0x80, (char *)raw);
    head->manufacturer = raw[0];
    head->version = raw[1];
    head->encoding = raw[2];
    head->bitsPerPixel = raw[3];
    head->xmin = ReadLE16(raw + 4);
    head->ymin = ReadLE16(raw + 6);
    head->xmax = ReadLE16(raw + 8);
    head->ymax = ReadLE16(raw + 10);
    head->planes = raw[0x41];
    head->bytesPerLine = ReadLE16(raw + 0x42);
    return head->version == 5 && head->encoding == 1 && head->xmin == 0 && head->ymin == 0 &&
           head->bitsPerPixel == 8;
}

// Dromed.exe 0x00649590: one run-length coded plane row of bytes bytes.
uchar PcxReadRow(IStoreStream *stream, uchar *to, short bytes)
{
    uchar *end = to + bytes;

    while (to < end) {
        uchar code;

        if (s_nPcxBufferPos >= PCX_BUFFER_SIZE) {
            stream->Read(PCX_BUFFER_SIZE, (char *)s_pPcxBuffer);
            s_nPcxBufferPos = 0;
        }
        code = s_pPcxBuffer[s_nPcxBufferPos++];
        if ((code & 0xC0) == 0xC0) {
            int count = code & 0x3F;
            uchar value;

            if (s_nPcxBufferPos >= PCX_BUFFER_SIZE) {
                stream->Read(PCX_BUFFER_SIZE, (char *)s_pPcxBuffer);
                s_nPcxBufferPos = 0;
            }
            value = s_pPcxBuffer[s_nPcxBufferPos++];
            if (to + count > end) {
                CriticalMsg(LogFmt("PCX decompression error: xpixel = %d", (int)(to - (end - bytes))),
                            __FILE__, 0x83);
                // The original writes the whole run past the row; the
                // port stops at the row's end.
                count = (int)(end - to);
            }
            memset(to, value, (size_t)count);
            to += count;
        } else {
            *to++ = code;
        }
    }
    return 1;
}

// Dromed.exe 0x006496B0: h rows of w pixels, row bytes apart in bits.
uchar PcxReadBody(IStoreStream *stream, uchar *bits, uchar type, short w, short h, ushort row,
                  ushort bytesPerLine)
{
    uchar *planes = NULL;
    int y;

    stream->SetPos(0x80);
    if (type == BMT_FLAT24) {
        planes = (uchar *)f_malloc((size_t)bytesPerLine * 3);
        if (planes == NULL)
            return 0;
    }
    for (y = 0; y < h; ++y) {
        if (type == BMT_FLAT8) {
            if (!PcxReadRow(stream, bits, (short)bytesPerLine))
                return 0;
        } else {
            int plane, x;

            for (plane = 0; plane < 3; ++plane) {
                if (!PcxReadRow(stream, planes + plane * bytesPerLine, (short)bytesPerLine))
                    return 0;
            }
            for (x = 0; x < w; ++x) {
                bits[x * 3] = planes[x];
                bits[x * 3 + 1] = planes[x + bytesPerLine];
                bits[x * 3 + 2] = planes[x + bytesPerLine * 2];
            }
        }
        bits += row;
    }
    if (type == BMT_FLAT24)
        f_free(planes);
    return 1;
}

// Dromed.exe 0x006497E0: one block from mem, the grs_bitmap followed by
// its pixels (with room for the last row's padding to bytesPerLine).
grs_bitmap *ResPcxReadImage(IStoreStream *stream, IResMemOverride *mem)
{
    PCXHEAD head;
    grs_bitmap *bm;
    ushort w, row;
    short h;
    int type, lineBytes;

    if (!PcxReadHeader(stream, &head))
        return NULL;
    w = (ushort)(head.xmax - head.xmin + 1);
    h = (short)(head.ymax - head.ymin + 1);
    if (head.planes == 1) {
        type = BMT_FLAT8;
        row = w;
        lineBytes = head.bytesPerLine;
    } else if (head.planes == 3) {
        type = BMT_FLAT24;
        row = (ushort)(w * 3);
        lineBytes = head.bytesPerLine * 3;
    } else {
        return NULL;
    }
    bm = (grs_bitmap *)mem->Alloc((ulong)(h * row + (lineBytes - row) + sizeof(grs_bitmap)));
    if (bm == NULL)
        return NULL;
    s_pPcxBuffer = (uchar *)f_malloc(PCX_BUFFER_SIZE);
    if (s_pPcxBuffer == NULL) {
        mem->Free(bm);
        return NULL;
    }
    s_nPcxBufferPos = PCX_BUFFER_SIZE;
    if (!PcxReadBody(stream, (uchar *)(bm + 1), (uchar)type, (short)w, h, row, (ushort)head.bytesPerLine)) {
        f_free(s_pPcxBuffer);
        mem->Free(bm);
        return NULL;
    }
    f_free(s_pPcxBuffer);
    gr_init_bitmap(bm, (uchar *)(bm + 1), type, 0, (short)w, h);
    return bm;
}

// Dromed.exe 0x00649960: the 768-byte RGB palette behind the marker byte 12
// at the end of an 8-bit PCX. (The original keeps the block when the
// marker is missing; the port gives it back.)
void *ResPcxReadPalette(IStoreStream *stream, IResMemOverride *mem)
{
    PCXHEAD head;
    uchar *palette;
    char marker;

    if (!PcxReadHeader(stream, &head) || head.planes != 1)
        return NULL;
    palette = (uchar *)mem->Alloc(0x300);
    if (palette == NULL)
        return NULL;
    stream->SetPos(stream->GetSize() - 0x301);
    stream->Read(1, &marker);
    if (marker != 12) {
        mem->Free(palette);
        return NULL;
    }
    stream->Read(0x300, (char *)palette);
    return palette;
}
