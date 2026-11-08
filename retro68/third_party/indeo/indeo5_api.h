/* Thief PPC: a small interface to FFmpeg's Indeo Video Interactive 5
 * decoder (indeo5.c, ivi.c, ivi_dsp.c from FFmpeg 4.3, LGPL 2.1+), used by
 * the platform layer's movie player (Platform/movie.cpp) for the game's
 * movies (IV50, 320x240). */
#ifndef THIEF_INDEO5_API_H
#define THIEF_INDEO5_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Indeo5 Indeo5;

/* The frame size comes from the AVI header (the decoder sets up its
   planes from it). */
Indeo5 *indeo5_open(int width, int height);
/* Decodes one frame of the stream. Returns 1 with the YUV 4:1:0 planes
   (Y, U, V; U and V a quarter of the size in each direction) when a
   picture is ready, 0 when the frame produced none, a negative value on
   errors. The planes stay valid until the next call. With skipOutput the
   frame is decoded (later frames need it) but no picture is produced;
   1 then only says the frame was decoded and planes are not set. */
int indeo5_decode(Indeo5 *decoder, const uint8_t *data, int size, int skipOutput, const uint8_t *planes[3],
                  int pitches[3], int *width, int *height);
/* Hands the luma plane of Haar-coded (scalable) streams to rows instead
   of planes[0]: for each pair of rows y, y + 1 the decoder calls rows with
   them and the chroma rows of y >> 2, while it computes them, so the
   whole plane is never stored (planes[0] is then NULL). NULL turns it
   off. Other streams still fill planes[0]. */
typedef void (*Indeo5RowProc)(void *user, int y, const uint8_t *row0, const uint8_t *row1, const uint8_t *cb,
                              const uint8_t *cr, int width);
void indeo5_set_row_output(Indeo5 *decoder, Indeo5RowProc rows, void *user);
void indeo5_close(Indeo5 *decoder);

#ifdef __cplusplus
}
#endif

#endif
