// Thief PPC: the movie player (see movie.h). The YUV conversion and the
// PCM ring are Mana PPC's (amstream.cpp, pcm.c), for Indeo 5 and 8-bit
// sound here.

#include <stdlib.h>
#include <string.h>

#ifdef macintosh
#include <Sound.h>
#endif

#include "avi.h"
#include "ddraw.h"
#include "indeo5_api.h"
#include "thief_movie.h"
#include "thief_platform.h"

// ---------------------------------------------------------------------------
// Sound: a Sound Manager channel fed with a ring of buffers. The AVI's
// 8-bit samples are offset binary, which the Sound Manager plays as they
// are.

#define PCM_BUFFERS 16
#define PCM_CHUNK (32 * 1024)

#ifdef macintosh

static SndChannelPtr s_pChannel;
static SndCallBackUPP s_pCallbackUPP;
static ExtSoundHeader s_aHeader[PCM_BUFFERS];
static volatile int s_aBusy[PCM_BUFFERS];
static unsigned char *s_apBuffer[PCM_BUFFERS];
static int s_nNext, s_nRate, s_nChannels, s_nBits;
#define PCM_CALLBACK_TAG 0x4D564931L  // 'MVI1'

// Interrupt time: a buffer has been played.
static pascal void ChannelCallback(SndChannelPtr, SndCommand *command)
{
    if (command->param2 == PCM_CALLBACK_TAG && command->param1 >= 0 && command->param1 < PCM_BUFFERS)
        s_aBusy[command->param1] = 0;
}

static int PcmOpen(int rate, int channels, int bits)
{
    int index;

    for (index = 0; index < PCM_BUFFERS; ++index) {
        if (s_apBuffer[index] == NULL && (s_apBuffer[index] = (unsigned char *)NewPtr(PCM_CHUNK)) == NULL)
            return 0;
        s_aBusy[index] = 0;
    }
    if (!s_pCallbackUPP)
        s_pCallbackUPP = NewSndCallBackUPP(ChannelCallback);
    if (SndNewChannel(&s_pChannel, sampledSynth, channels == 2 ? initStereo : initMono, s_pCallbackUPP) != noErr) {
        ThiefLogAlways("movie: SndNewChannel failed");
        s_pChannel = NULL;
        return 0;
    }
    s_nNext = 0;
    s_nRate = rate;
    s_nChannels = channels;
    s_nBits = bits;
    return 1;
}

static void QueueSlot(int slot, const unsigned char *from, unsigned long bytes)
{
    unsigned long index;
    SndCommand command;

    if (s_nBits == 16) {
        // Little-endian 16-bit samples into the Sound Manager's order.
        for (index = 0; index + 1 < bytes; index += 2) {
            s_apBuffer[slot][index] = from[index + 1];
            s_apBuffer[slot][index + 1] = from[index];
        }
    } else {
        memcpy(s_apBuffer[slot], from, bytes);
    }
    memset(&s_aHeader[slot], 0, sizeof(s_aHeader[slot]));
    s_aHeader[slot].samplePtr = (Ptr)s_apBuffer[slot];
    s_aHeader[slot].numChannels = s_nChannels;
    s_aHeader[slot].sampleRate = (UnsignedFixed)((unsigned long)s_nRate << 16);
    s_aHeader[slot].encode = extSH;
    s_aHeader[slot].baseFrequency = kMiddleC;
    s_aHeader[slot].numFrames = (long)(bytes / (unsigned long)(s_nBits / 8 * s_nChannels));
    s_aHeader[slot].sampleSize = (short)s_nBits;
    s_aBusy[slot] = 1;
    command.cmd = bufferCmd;
    command.param1 = 0;
    command.param2 = (long)&s_aHeader[slot];
    SndDoCommand(s_pChannel, &command, true);
    command.cmd = callBackCmd;
    command.param1 = (short)slot;
    command.param2 = PCM_CALLBACK_TAG;
    SndDoCommand(s_pChannel, &command, true);
}

// A chunk larger than one buffer goes into several; it is taken only when
// all of them are free. 0: try again later.
static int PcmQueue(const void *samples, unsigned long bytes)
{
    const unsigned char *from = (const unsigned char *)samples;
    unsigned long pieces = (bytes + PCM_CHUNK - 1) / PCM_CHUNK, piece;

    if (s_pChannel == NULL)
        return 1;
    if (pieces > PCM_BUFFERS) {
        ThiefLog("movie: %lu-byte sound chunk does not fit the ring; dropped", bytes);
        return 1;
    }
    for (piece = 0; piece < pieces; ++piece)
        if (s_aBusy[(s_nNext + piece) % PCM_BUFFERS])
            return 0;
    for (piece = 0; piece < pieces; ++piece) {
        unsigned long size = bytes - piece * PCM_CHUNK < PCM_CHUNK ? bytes - piece * PCM_CHUNK : PCM_CHUNK;
        QueueSlot(s_nNext, from + piece * PCM_CHUNK, size);
        s_nNext = (s_nNext + 1) % PCM_BUFFERS;
    }
    return 1;
}

static void PcmClose()
{
    if (s_pChannel)
        SndDisposeChannel(s_pChannel, true);
    s_pChannel = NULL;
}

#else

static int PcmOpen(int rate, int channels, int bits)
{
    ThiefLog("movie: sound %d Hz, %d channels, %d bit (no output on the host)", rate, channels, bits);
    return 1;
}

static int PcmQueue(const void *, unsigned long)
{
    return 1;
}

static void PcmClose()
{
}

#endif

// ---------------------------------------------------------------------------
// YUV 4:1:0 -> RGB555 or RGB565 (ITU-R BT.601, video range)

static int s_aY[256], s_aRV[256], s_aGU[256], s_aGV[256], s_aBU[256];
static unsigned char s_aClamp[1024];
static bool s_bTables;

static void InitTables()
{
    if (s_bTables)
        return;
    for (int i = 0; i < 256; i++) {
        s_aY[i] = (i - 16) * 76309 >> 16;     // 1.164
        s_aRV[i] = (i - 128) * 104597 >> 16;  // 1.596
        s_aGU[i] = (i - 128) * 25675 >> 16;   // 0.392
        s_aGV[i] = (i - 128) * 53279 >> 16;   // 0.813
        s_aBU[i] = (i - 128) * 132201 >> 16;  // 2.017
    }
    for (int i = 0; i < 1024; i++) {
        int value = i - 384;
        s_aClamp[i] = (unsigned char)(value < 0 ? 0 : value > 255 ? 255 : value);
    }
    s_bTables = true;
}

// One movie row into a screen row, each pixel repeated xScale times.
static void ConvertRow(const unsigned char *luma, const unsigned char *cb, const unsigned char *cr, int width,
                       int xScale, unsigned short *to)
{
    const unsigned char *clamp = s_aClamp + 384;
    int redShift = ThiefDDrawIsRGB555() ? 10 : 11, greenShift = ThiefDDrawIsRGB555() ? 3 : 2;

    for (int x = 0; x < width; x += 4) {
        int u = cb[x >> 2], v = cr[x >> 2];
        int rv = s_aRV[v], g = s_aGU[u] + s_aGV[v], bu = s_aBU[u];
        int end = width - x < 4 ? width - x : 4;

        for (int i = 0; i < end; i++) {
            int l = s_aY[luma[x + i]];
            unsigned short pixel = (unsigned short)((clamp[l + rv] >> 3) << redShift |
                                                    (clamp[l - g] >> greenShift) << 5 | clamp[l + bu] >> 3);

            for (int k = 0; k < xScale; k++)
                *to++ = pixel;
        }
    }
}

// The frame into the target rectangle: an integer scale (2 for the game's
// 320x240 movies at 640x480), centred, rows repeated by copying.
static void ShowFrame(const uint8_t *const planes[3], const int pitches[3], int width, int height,
                      const RECT *target)
{
    unsigned int screenWidth, screenHeight, pitch;
    unsigned short *screen = ThiefDDrawScreenBuffer(&screenWidth, &screenHeight, &pitch);
    int scale, left, top;
    RECT area;

    if (screen == NULL || width <= 0 || height <= 0)
        return;
    scale = (int)(target->right - target->left) / width;
    if ((int)(target->bottom - target->top) / height < scale)
        scale = (int)(target->bottom - target->top) / height;
    if (scale < 1)
        scale = 1;
    left = (int)target->left + ((int)(target->right - target->left) - width * scale) / 2;
    top = (int)target->top + ((int)(target->bottom - target->top) - height * scale) / 2;
    if (left < 0 || top < 0 || left + width * scale > (int)screenWidth || top + height * scale > (int)screenHeight)
        return;
    for (int y = 0; y < height; y++) {
        unsigned short *row = (unsigned short *)((unsigned char *)screen + (top + y * scale) * pitch) + left;

        ConvertRow(planes[0] + y * pitches[0], planes[1] + (y >> 2) * pitches[1], planes[2] + (y >> 2) * pitches[2],
                   width, scale, row);
        for (int k = 1; k < scale; k++)
            memcpy((unsigned char *)row + k * pitch, row, (size_t)(width * scale) * 2);
    }
    area.left = left;
    area.top = top;
    area.right = left + width * scale;
    area.bottom = top + height * scale;
    ThiefDDrawPresentScreenArea(&area);
}

// The frame's area cleared to black once at the start (the original's
// renderer filled the target rectangle's borders).
static void ClearTarget(const RECT *target)
{
    unsigned int screenWidth, screenHeight, pitch;
    unsigned short *screen = ThiefDDrawScreenBuffer(&screenWidth, &screenHeight, &pitch);
    LONG y;

    if (screen == NULL || target->right > (LONG)screenWidth || target->bottom > (LONG)screenHeight)
        return;
    for (y = target->top; y < target->bottom; y++)
        memset((unsigned short *)((unsigned char *)screen + y * pitch) + target->left, 0,
               (size_t)(target->right - target->left) * 2);
    ThiefDDrawPresentScreenArea(target);
}

// Messages while playing: a key or mouse button ends the movie (unless
// unskippable); they are not passed on, as actmovie flushed the queues.
static bool PumpMessages(int unskippable)
{
    MSG message;
    bool stop = false;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        switch (message.message) {
        case WM_QUIT:
            PostQuitMessage((int)message.wParam);
            return true;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
            if (!unskippable)
                stop = true;
            break;
        case WM_KEYUP:
        case WM_SYSKEYUP:
        case WM_CHAR:
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
            break;
        default:
            TranslateMessage(&message);
            DispatchMessageA(&message);
            break;
        }
    }
    return stop;
}

extern "C" int ThiefMoviePlay(const char *windowsPath, const RECT *target, int unskippable)
{
    AviFile avi;
    Indeo5 *decoder;
    unsigned char *chunk = NULL;
    unsigned long chunkSize = 0, start, now, due, shown = 0, dropped = 0;
    int frame, audio = 0, sound, skipped = 0;

    if (!AviOpen(&avi, windowsPath))
        return 0;
    if (memcmp(avi.videoCodec, "IV50", 4) != 0 && memcmp(avi.videoCodec, "iv50", 4) != 0) {
        ThiefLogAlways("movie: %s is %s, not Indeo 5", windowsPath, avi.videoCodec);
        AviClose(&avi);
        return 0;
    }
    decoder = indeo5_open(avi.width, avi.height);
    if (decoder == NULL) {
        ThiefLogAlways("movie: Indeo 5 decoder for %dx%d failed", avi.width, avi.height);
        AviClose(&avi);
        return 0;
    }
    InitTables();
    ClearTarget(target);
    sound = avi.audioChunkCount > 0 && PcmOpen(avi.audioRate, avi.audioChannels, avi.audioBits);
    start = GetTickCount();
    for (frame = 0; frame < avi.videoChunkCount && !skipped; ++frame) {
        const AviChunk *video = &avi.videoChunks[frame];
        const uint8_t *planes[3];
        int pitches[3], width, height, late;

        // Sound up to the ring's capacity ahead.
        while (sound && audio < avi.audioChunkCount) {
            const AviChunk *piece = &avi.audioChunks[audio];

            if (piece->size > chunkSize) {
                free(chunk);
                chunkSize = piece->size;
                chunk = (unsigned char *)malloc(chunkSize);
            }
            if (chunk == NULL || !AviRead(&avi, piece, chunk) || !PcmQueue(chunk, piece->size))
                break;
            ++audio;
        }
        due = start + (unsigned long)((double)frame * avi.microsecondsPerFrame / 1000.0);
        now = GetTickCount();
        late = now > due + avi.microsecondsPerFrame / 1000;
        if (video->size > chunkSize) {
            free(chunk);
            chunkSize = video->size;
            chunk = (unsigned char *)malloc(chunkSize);
        }
        if (video->size == 0 || chunk == NULL || !AviRead(&avi, video, chunk))
            continue;
        // A frame too late is still decoded (the next ones need it).
        if (indeo5_decode(decoder, chunk, (int)video->size, late, planes, pitches, &width, &height) == 1 && !late) {
            while (GetTickCount() < due)
                if (PumpMessages(unskippable)) {
                    skipped = 1;
                    break;
                }
            if (skipped)
                break;
            ShowFrame(planes, pitches, width, height, target);
            ++shown;
        } else if (late) {
            ++dropped;
        }
        if (PumpMessages(unskippable))
            skipped = 1;
    }
    PcmClose();
    ThiefLogAlways("movie: %s %d of %d frames, %lu shown, %lu dropped, %lu ms%s", windowsPath, frame,
                   avi.videoChunkCount, shown, dropped, (unsigned long)(GetTickCount() - start),
                   skipped ? " (skipped)" : "");
    free(chunk);
    indeo5_close(decoder);
    AviClose(&avi);
    ThiefDDrawInvalidate();
    return 1;
}
