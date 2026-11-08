/* Thief PPC: see indeo5_api.h. */

#include "ffcompat.h"
#include "indeo5_api.h"

extern AVCodec ff_indeo5_decoder;

#define PADDING 64

struct Indeo5 {
    AVCodecContext context;
    AVFrame *frame;
    uint8_t *packet;
    int packetSize;
};

Indeo5 *indeo5_open(int width, int height)
{
    Indeo5 *decoder = (Indeo5 *)calloc(1, sizeof(Indeo5));

    if (decoder == NULL)
        return NULL;
    decoder->context.codec_id = AV_CODEC_ID_INDEO5;
    decoder->context.max_pixels = INT_MAX;
    decoder->context.width = width;
    decoder->context.height = height;
    decoder->context.priv_data = calloc(1, (size_t)ff_indeo5_decoder.priv_data_size);
    decoder->frame = av_frame_alloc();
    if (decoder->context.priv_data == NULL || decoder->frame == NULL ||
        ff_indeo5_decoder.init(&decoder->context) < 0) {
        indeo5_close(decoder);
        return NULL;
    }
    return decoder;
}

int indeo5_decode(Indeo5 *decoder, const uint8_t *data, int size, int skipOutput, const uint8_t *planes[3],
                  int pitches[3], int *width, int *height)
{
    AVPacket packet;
    int got = 0, result, i;

    if (size + PADDING > decoder->packetSize) {
        free(decoder->packet);
        decoder->packetSize = size + PADDING;
        decoder->packet = (uint8_t *)malloc((size_t)decoder->packetSize);
        if (decoder->packet == NULL) {
            decoder->packetSize = 0;
            return AVERROR(ENOMEM);
        }
    }
    memcpy(decoder->packet, data, (size_t)size);
    memset(decoder->packet + size, 0, PADDING);
    packet.data = decoder->packet;
    packet.size = size;
    /* FFmpeg hands the decoder an empty frame each time; the port keeps
       the frame and its buffer (ff_get_buffer reuses it), which saves an
       allocation of the whole picture per frame. */
    decoder->context.skip_output = skipOutput;
    result = ff_indeo5_decoder.decode(&decoder->context, decoder->frame, &got, &packet);
    if (result < 0)
        return result;
    if (!got)
        return 0;
    if (skipOutput)
        return 1;
    /* A delayed frame decoded while its output was skipped has no picture. */
    if (decoder->frame->data[1] == NULL)
        return 0;
    for (i = 0; i < 3; ++i) {
        planes[i] = decoder->frame->data[i];
        pitches[i] = decoder->frame->linesize[i];
    }

    *width = decoder->context.width;
    *height = decoder->context.height;
    return 1;
}

void indeo5_set_row_output(Indeo5 *decoder, Indeo5RowProc rows, void *user)
{
    decoder->context.row_sink = rows;
    decoder->context.row_sink_user = user;
}

void indeo5_close(Indeo5 *decoder)
{
    if (decoder == NULL)
        return;
    if (decoder->context.priv_data)
        ff_indeo5_decoder.close(&decoder->context);
    free(decoder->context.priv_data);
    av_frame_free(&decoder->frame);
    free(decoder->packet);
    free(decoder);
}
