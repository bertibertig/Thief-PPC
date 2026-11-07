// Thief PPC: x:\prj\tech\libsrc\sndsrc\imaadpcm.cpp.
//
// The step and index tables are those of the IMA ADPCM standard (IMA
// Digital Audio Focus and Technical Working Groups, 1992), the same values
// as at Dromed.exe 0x007A7EB8 / 0x007A7E78.

#include "imaadpcm.h"

static const int s_aIndexTable[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8,
};

static const int s_aStepTable[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
};

// Dromed.exe 0x00633510
IMAADPCM::IMAADPCM() : m_nSample(0), m_nIndex(0), m_nHighNibble(0), m_nByte(0)
{
}

// Dromed.exe 0x00633550
IMAADPCM::~IMAADPCM()
{
}

// Dromed.exe 0x00633560
void IMAADPCM::Init(int sample, int index)
{
    m_nSample = sample;
    m_nIndex = index;
    m_nHighNibble = 0;
    m_nByte = 0;
}

// Dromed.exe 0x00633580: sample (16 bits), index (8), the current byte's
// high nibble (4), the nibble flag (1).
ulong IMAADPCM::GetState()
{
    return ((((ulong)(m_nByte & 0xF0) | ((ulong)(m_nHighNibble & 1) << 8)) << 4 | (ulong)(m_nIndex & 0xFF)) << 16) |
           ((ulong)m_nSample & 0xFFFF);
}

// Dromed.exe 0x006335C0
void IMAADPCM::SetState(ulong state)
{
    m_nSample = (short)state;
    m_nIndex = (int)((state >> 16) & 0xFF);
    m_nByte = (int)((state >> 20) & 0xF0);
    m_nHighNibble = (uint)((state >> 28) & 1);
}

// Dromed.exe 0x00633600
long IMAADPCM::Decompress(char *from, short *to, long count)
{
    long consumed = 0;

    while (count > 0) {
        int code, step, delta;

        if (m_nHighNibble == 0) {
            code = from[consumed];
            m_nByte = code;
        } else {
            code = m_nByte >> 4;
            ++consumed;
        }
        m_nHighNibble ^= 1;
        step = s_aStepTable[m_nIndex];
        delta = 0;
        if (code & 4)
            delta = step;
        if (code & 2)
            delta += step >> 1;
        if (code & 1)
            delta += step >> 2;
        delta += step >> 3;
        if (code & 8)
            delta = -delta;
        m_nSample += delta;
        if (m_nSample >= 0x8000)
            m_nSample = 0x7FFF;
        else if (m_nSample < -0x8000)
            m_nSample = -0x8000;
        m_nIndex += s_aIndexTable[code & 0xF];
        if (m_nIndex < 0)
            m_nIndex = 0;
        else if (m_nIndex > 88)
            m_nIndex = 88;
        *to++ = (short)m_nSample;
        --count;
    }
    return consumed;
}

// Dromed.exe 0x006336F0. The block header is little-endian (sample,
// index byte, reserved byte).
short *DecompressIMABlockPartial(short *from, short *to, int count, int first, ulong *state)
{
    IMAADPCM decoder;
    char *position;

    if (!first) {
        decoder.SetState(*state);
        position = (char *)from + decoder.Decompress((char *)from, to, count);
        *state = decoder.GetState();
        return (short *)position;
    }
    {
        const uchar *header = (const uchar *)from;
        short sample = (short)(header[0] | (header[1] << 8));

        position = (char *)from + 4;
        *to = sample;
        if (count > 1) {
            decoder.Init(sample, header[2]);
            position += decoder.Decompress(position, to + 1, count - 1);
        }
    }
    *state = decoder.GetState();
    return (short *)position;
}
