// Thief PPC host test: sndsrc's IMA ADPCM decoder (Tech/sndsrc/imaadpcm)
// on a WAV from the user's data, decoded block by block as the stand-in
// startup does, against a reference decoding (raw s16le, e.g. ffmpeg's).
//
//   ffmpeg -i GAR003.WAV -f s16le -acodec pcm_s16le ref.raw
//   g++ -m32 -std=gnu++98 -I retro68/Tech/lg -I retro68/Tech/sndsrc \
//       -I retro68/Platform -idirafter retro68/Platform/win32-include \
//       tests/host/imaadpcm_test.cpp retro68/Tech/sndsrc/imaadpcm.cpp \
//       -o imaadpcm_test && ./imaadpcm_test GAR003.WAV ref.raw

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "imaadpcm.h"

static unsigned long LE(const unsigned char *bytes, int count)
{
    unsigned long value = 0;

    while (count-- > 0)
        value = (value << 8) | bytes[count];
    return value;
}

static unsigned char *Load(const char *path, long *size)
{
    FILE *file = fopen(path, "rb");
    unsigned char *bytes;

    if (file == NULL) {
        perror(path);
        exit(1);
    }
    fseek(file, 0, SEEK_END);
    *size = ftell(file);
    fseek(file, 0, SEEK_SET);
    bytes = (unsigned char *)malloc((size_t)*size);
    if (fread(bytes, 1, (size_t)*size, file) != (size_t)*size)
        exit(1);
    fclose(file);
    return bytes;
}

int main(int argc, char **argv)
{
    unsigned char *wave, *format = NULL, *data = NULL, *reference;
    long size, referenceSize, offset, dataBytes = 0;
    unsigned long blockAlign, perBlock, samples, decoded = 0, block, state = 0, i;
    short *pcm;

    if (argc != 3) {
        fprintf(stderr, "usage: %s FILE.WAV REFERENCE.s16le\n", argv[0]);
        return 2;
    }
    wave = Load(argv[1], &size);
    reference = Load(argv[2], &referenceSize);
    for (offset = 12; offset + 8 <= size; offset += 8 + ((LE(wave + offset + 4, 4) + 1) & ~1UL)) {
        if (memcmp(wave + offset, "fmt ", 4) == 0)
            format = wave + offset + 8;
        else if (memcmp(wave + offset, "data", 4) == 0) {
            data = wave + offset + 8;
            dataBytes = (long)LE(wave + offset + 4, 4);
        }
    }
    if (format == NULL || data == NULL || LE(format, 2) != 0x11 || LE(format + 2, 2) != 1) {
        fprintf(stderr, "not mono IMA ADPCM\n");
        return 1;
    }
    blockAlign = LE(format + 12, 2);
    perBlock = LE(format + 18, 2);
    samples = (unsigned long)(dataBytes / (long)blockAlign) * perBlock;
    if (dataBytes % (long)blockAlign > 4)
        samples += (unsigned long)(dataBytes % (long)blockAlign - 4) * 2 + 1;
    pcm = (short *)malloc(samples * 2);
    for (block = 0; decoded < samples; ++block) {
        unsigned long count = samples - decoded < perBlock ? samples - decoded : perBlock;

        DecompressIMABlockPartial((short *)(data + block * blockAlign), pcm + decoded, (int)count, 1, &state);
        decoded += count;
    }
    if ((unsigned long)referenceSize != samples * 2) {
        fprintf(stderr, "%lu samples, reference has %ld\n", samples, referenceSize / 2);
        return 1;
    }
    for (i = 0; i < samples; ++i) {
        if (pcm[i] != (short)LE(reference + i * 2, 2)) {
            fprintf(stderr, "sample %lu: %d, reference %d\n", i, pcm[i], (short)LE(reference + i * 2, 2));
            return 1;
        }
    }
    printf("%s: %lu samples identical\n", argv[1], samples);
    return 0;
}
