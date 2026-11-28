// Thief PPC: x:\prj\tech\libsrc\script\multparm.cpp (Dromed.exe module
// multparm.obj): the out-of-line part of cMultiParm, a vector as text.

#include "multparm.h"

cMultiParm::uScratch cMultiParm::gm_Scratch;

// Dromed.exe 0x00630CC0: "%f, %f, %f" into the scratch buffer.
void cMultiParm::VecToTempString() const
{
    snprintf(gm_Scratch.szBuf, sizeof(gm_Scratch.szBuf), "%f, %f, %f", (double)pVec->x, (double)pVec->y,
             (double)pVec->z);
}

// The header's inline conversion to text (int as itoa, float as _gcvt
// with 32 digits, a vector through VecToTempString).
cMultiParm::operator const char *() const
{
    switch (type) {
    case kMT_Int:
        snprintf(gm_Scratch.szBuf, sizeof(gm_Scratch.szBuf), "%d", i);
        return gm_Scratch.szBuf;
    case kMT_Float:
        snprintf(gm_Scratch.szBuf, sizeof(gm_Scratch.szBuf), "%.32g", (double)f);
        return gm_Scratch.szBuf;
    case kMT_String:
        return psz;
    case kMT_Vector:
        VecToTempString();
        return gm_Scratch.szBuf;
    default:
        gm_Scratch.szBuf[0] = 0;
        return gm_Scratch.szBuf;
    }
}
