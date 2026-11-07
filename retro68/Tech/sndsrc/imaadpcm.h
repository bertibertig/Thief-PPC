// Thief PPC: x:\prj\tech\libsrc\sndsrc\imaadpcm: the IMA ADPCM decoder of
// the sound sources (the speech and most effects in snd.crf are Microsoft
// IMA ADPCM WAVs, 4 bits per sample).
#ifndef IMAADPCM_H
#define IMAADPCM_H

#include "lg.h"

class IMAADPCM {
public:
    IMAADPCM();
    virtual ~IMAADPCM();

    void Init(int sample, int index);
    // The decoder state packed into 32 bits (the sound source keeps it
    // between partial block decodes).
    ulong GetState();
    void SetState(ulong state);
    // count samples from the nibbles at from (low nibble first); the
    // number of whole bytes consumed.
    long Decompress(char *from, short *to, long count);

private:
    int m_nSample;      // +0x04
    int m_nIndex;       // +0x08
    uint m_nHighNibble; // +0x0C 1: the next sample is in the high nibble
    int m_nByte;        // +0x10 the current byte
};

// The start of a block (first: a 4-byte header with the first sample and
// the step index) or its continuation from *state; returns the input
// position after count samples.
short *DecompressIMABlockPartial(short *from, short *to, int count, int first, ulong *state);

#endif
