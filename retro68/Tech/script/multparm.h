// Thief PPC: x:\prj\tech\libsrc\script\multparm.h (and multparm.cpp):
// the script system's variant value, sMultiParm / cMultiParm.
//
// 1.37's layout (8 bytes): the value at +0 (int, float, char * or
// mxs_vector *), the type at +4. Types: 0 undefined, 1 int, 2 float,
// 3 string, 4 vector; strings and vectors are malloc'ed and owned by the
// parm (1.37 frees them for type >= 3, there is no object type yet).
// Copies are deep. The conversions to int, float, string and vector are
// the header's inline ones; a vector as a string goes through the static
// scratch buffer (VecToTempString).
#ifndef MULTPARM_H
#define MULTPARM_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lg.h"
#include "matrixs.h"

enum eMultiParmType {
    kMT_Undef = 0,
    kMT_Int = 1,
    kMT_Float = 2,
    kMT_String = 3,
    kMT_Vector = 4
};

struct sMultiParm {
    union {
        int i;
        float f;
        char *psz;
        mxs_vector *pVec;
    };
    int type; // eMultiParmType, 4 bytes on disk and in memory
};

// The header's macros (InitParm, CopyParm, ClearParm, ...) as functions.
inline void InitParm(sMultiParm *parm)
{
    parm->type = kMT_Undef;
}

inline void FreeParmData(sMultiParm *parm)
{
    if (parm->type >= kMT_String)
        free(parm->psz);
}

inline void ClearParm(sMultiParm *parm)
{
    FreeParmData(parm);
    parm->type = kMT_Undef;
}

inline void CopyParm(sMultiParm *to, const sMultiParm *from)
{
    FreeParmData(to);
    to->type = from->type;
    if (from->type == kMT_String) {
        to->psz = (char *)malloc(strlen(from->psz) + 1);
        strcpy(to->psz, from->psz);
    } else if (from->type == kMT_Vector) {
        to->pVec = (mxs_vector *)malloc(sizeof(mxs_vector));
        *to->pVec = *from->pVec;
    } else {
        to->i = from->i;
    }
}

class cMultiParm : public sMultiParm {
public:
    cMultiParm() { InitParm(this); }
    cMultiParm(int value) { SetInt(value); }
    cMultiParm(float value) { SetFloat(value); }
    cMultiParm(double value) { SetFloat((float)value); }
    cMultiParm(const char *value) { SetString(value); }
    cMultiParm(const mxs_vector &value) { SetVector(value); }
    cMultiParm(const sMultiParm &parm)
    {
        InitParm(this);
        CopyParm(this, &parm);
    }
    cMultiParm(const cMultiParm &parm) : sMultiParm()
    {
        InitParm(this);
        CopyParm(this, &parm);
    }
    ~cMultiParm() { FreeParmData(this); }

    const cMultiParm &operator=(int value)
    {
        FreeParmData(this);
        SetInt(value);
        return *this;
    }
    const cMultiParm &operator=(float value)
    {
        FreeParmData(this);
        SetFloat(value);
        return *this;
    }
    const cMultiParm &operator=(double value) { return operator=((float)value); }
    const cMultiParm &operator=(const char *value)
    {
        FreeParmData(this);
        SetString(value);
        return *this;
    }
    const cMultiParm &operator=(const mxs_vector &value)
    {
        FreeParmData(this);
        SetVector(value);
        return *this;
    }
    const cMultiParm &operator=(const sMultiParm &parm)
    {
        if (&parm != this)
            CopyParm(this, &parm);
        return *this;
    }
    const cMultiParm &operator=(const cMultiParm &parm)
    {
        if (&parm != this)
            CopyParm(this, &parm);
        return *this;
    }

    operator int() const
    {
        switch (type) {
        case kMT_Int:
            return i;
        case kMT_Float:
            return (int)f;
        case kMT_String:
            return atoi(psz);
        default:
            return 0;
        }
    }
    operator float() const
    {
        switch (type) {
        case kMT_Int:
            return (float)i;
        case kMT_Float:
            return f;
        case kMT_String:
            return (float)atof(psz);
        default:
            return 0.0f;
        }
    }
    operator const char *() const;
    // The script headers' comparisons: with a string the value as text,
    // case-sensitive (miss01.osm 0x10021E30); with an int the value as
    // an int (port: so that parm == 0 is not the string comparison).
    int operator==(const char *s) const { return strcmp((const char *)*this, s) == 0; }
    int operator==(int value) const { return (int)*this == value; }
    operator const mxs_vector &() const
    {
        if (type == kMT_Vector)
            return *pVec;
        memset(&gm_Scratch.vec, 0, sizeof(gm_Scratch.vec));
        return gm_Scratch.vec;
    }

private:
    void SetInt(int value)
    {
        i = value;
        type = kMT_Int;
    }
    void SetFloat(float value)
    {
        f = value;
        type = kMT_Float;
    }
    void SetString(const char *value)
    {
        psz = (char *)malloc(strlen(value) + 1);
        strcpy(psz, value);
        type = kMT_String;
    }
    void SetVector(const mxs_vector &value)
    {
        pVec = (mxs_vector *)malloc(sizeof(mxs_vector));
        *pVec = value;
        type = kMT_Vector;
    }
    void VecToTempString() const;

    // The conversions' static scratch space (multparm.cpp).
    union uScratch {
        char szBuf[128];
        mxs_vector vec;
    };
    static uScratch gm_Scratch;
};

#endif
