// Thief PPC: the motion set (motion\motset.cpp), read side, and the
// capture data callbacks.
//
// cMotionSet::Load (Dromed.exe 0x00537620): the motions' name map, the
// sMotStuff count u32 and records (flags u32, blend length u16, end
// direction u16, translation 3 f32, duration f32), then the motion count
// u32 and per motion (cMpsMotion::Read 0x00536960) the mps_motion record
// (112 bytes: info: type s32, signature u32, frames f32, frequency s32,
// motion number s32, name char[12], app type u8, app data u8[63]; then
// component count s32, a pointer, flag count s32, a pointer), the
// components (type s32, joint s32, handle u32) and the flags (frame s32,
// flag u32).
//
// MotCompRotCallback (0x00538110) and MotCompXlatCallback read a motion's
// capture data (motdmnge.c: "<name>_.mc" from motions\): a table (entry
// count s32, offsets u32[count]), each entry the channel's values for
// every frame (quaternions w x y z f32, the translation 3 f32), and
// interpolate between whole frames (quat_slerp, mx_interpolate_vec). The
// neck fix-up of some motions (MotDescNeckFixed) and the in-place hack
// (E398_HACK) are left out.

#include "motdb.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "storezip.h"

struct sMotionData {
    uchar *data;                // the .mc file
    ulong size;
    int tried;
};

static cNameMap s_Names;
static sMotStuff *s_pStuff;
static sMpsMotion *s_pMotion;
static sMotionData *s_pData;
static int s_nMotions;
static cZipStorage *s_pArchive;

int MotionSetLoad(cBlockReader *r, cZipStorage *archive)
{
    int i, n;

    if (!s_Names.Load(r))
        return FALSE;
    n = (int)r->U32();
    if (!r->ok || n < 0 || n > 65536)
        return FALSE;
    s_pStuff = (sMotStuff *)f_malloc(sizeof(sMotStuff) * (n ? n : 1));
    for (i = 0; i < n; ++i) {
        s_pStuff[i].flags = r->U32();
        s_pStuff[i].blendLength = r->U16();
        s_pStuff[i].endDirAction = r->U16();
        r->Vector(&s_pStuff[i].xlat);
        s_pStuff[i].duration = r->F32();
    }
    n = (int)r->U32();
    if (!r->ok || n < 0 || n > 65536)
        return FALSE;
    s_pMotion = (sMpsMotion *)f_malloc(sizeof(sMpsMotion) * (n ? n : 1));
    s_pData = (sMotionData *)f_malloc(sizeof(sMotionData) * (n ? n : 1));
    memset(s_pMotion, 0, sizeof(sMpsMotion) * (n ? n : 1));
    memset(s_pData, 0, sizeof(sMotionData) * (n ? n : 1));
    for (i = 0; i < n; ++i) {
        sMpsMotion *m = &s_pMotion[i];
        int k;

        s_nMotions = i + 1;
        m->type = r->S32();
        m->sig = r->U32();
        m->numFrames = r->F32();
        m->freq = r->S32();
        m->motNum = r->S32();
        r->Bytes(m->name, 12);
        m->name[11] = 0;
        r->Skip(64);            // app type, app data
        m->numComponents = (int)r->S32();
        r->Skip(4);
        m->numFlags = (int)r->S32();
        r->Skip(4);
        if (!r->ok || m->type != MT_CAPTURE || m->numComponents < 0 || m->numComponents > 64 || m->numFlags < 0 ||
            m->numFlags > 4096) {
            m->numComponents = m->numFlags = 0;
            return FALSE;
        }
        m->components = (sMpsCompMotion *)f_malloc(sizeof(sMpsCompMotion) * (m->numComponents + 1));
        for (k = 0; k < m->numComponents; ++k) {
            m->components[k].type = r->S32();
            m->components[k].joint = r->S32();
            m->components[k].handle = r->U32();
        }
        m->flags = (sMpsMotionFlag *)f_malloc(sizeof(sMpsMotionFlag) * (m->numFlags + 1));
        for (k = 0; k < m->numFlags; ++k) {
            m->flags[k].frame = r->S32();
            m->flags[k].flag = r->U32();
        }
    }
    s_pArchive = archive;
    if (archive)
        archive->AddRef();
    return r->ok;
}

void MotionSetClose(void)
{
    int i;

    for (i = 0; i < s_nMotions; ++i) {
        f_free(s_pMotion[i].components);
        f_free(s_pMotion[i].flags);
        if (s_pData[i].data)
            f_free(s_pData[i].data);
    }
    if (s_pMotion)
        f_free(s_pMotion);
    if (s_pData)
        f_free(s_pData);
    if (s_pStuff)
        f_free(s_pStuff);
    s_pMotion = NULL;
    s_pData = NULL;
    s_pStuff = NULL;
    s_nMotions = 0;
    s_Names.Clear();
    if (s_pArchive)
        s_pArchive->Release();
    s_pArchive = NULL;
}

const sMpsMotion *MotionSetGet(int motion)
{
    return motion >= 0 && motion < s_nMotions ? &s_pMotion[motion] : NULL;
}

const sMotStuff *MotionSetStuff(int motion)
{
    return motion >= 0 && motion < s_nMotions ? &s_pStuff[motion] : NULL;
}

const char *MotionSetName(int motion)
{
    return s_Names.NameFromID(motion);
}

// MotDmngeLock: the motion's "<name>_.mc", read once and kept.
static const uchar *LockData(const sMpsMotion *m, ulong *size)
{
    int index = (int)(m - s_pMotion);
    sMotionData *d = &s_pData[index];
    const char *name;
    char file[32];
    IStoreStream *stream;

    *size = d->size;
    if (d->tried)
        return d->data;
    d->tried = TRUE;
    name = MotionSetName(index);
    if (name == NULL || s_pArchive == NULL)
        return NULL;
    sprintf(file, "%.15s_.mc", name);
    if ((stream = s_pArchive->OpenStream(file, 0)) == NULL) {
        ThiefLogAlways("motset: %s not in motions.crf", file);
        return NULL;
    }
    d->size = (ulong)stream->GetSize();
    d->data = (uchar *)f_malloc(d->size ? d->size : 1);
    if (d->size && stream->Read((long)d->size, (char *)d->data) != (long)d->size) {
        f_free(d->data);
        d->data = NULL;
        d->size = 0;
    }
    stream->Close();
    stream->Release();
    *size = d->size;
    return d->data;
}

static ulong LE32(const uchar *p)
{
    return (ulong)p[0] | (ulong)p[1] << 8 | (ulong)p[2] << 16 | (ulong)p[3] << 24;
}

static float LEFloat(const uchar *p)
{
    ulong u = LE32(p);
    float f;

    memcpy(&f, &u, 4);
    return f;
}

// The channel's values, NULL when the table or the frames are not there.
static const uchar *Channel(const sMpsMotion *m, const sMpsCompMotion *c, ulong stride)
{
    ulong size, count, offset;
    const uchar *d = LockData(m, &size);

    if (d == NULL || size < 4)
        return NULL;
    count = LE32(d);
    if (c->handle >= count || 4 + 4 * (c->handle + 1) > size)
        return NULL;
    offset = LE32(d + 4 + 4 * c->handle);
    if (m->numFrames < 1 || offset + stride * (ulong)m->numFrames > size)
        return NULL;
    return d + offset;
}

// Whole frame and fraction, clamped to the motion.
static int Frame(const sMpsMotion *m, float frame, float *frac)
{
    int last = (int)m->numFrames - 1, i;

    if (frame < 0)
        frame = 0;
    i = (int)frame;
    if (i >= last) {
        *frac = 0;
        return last;
    }
    *frac = frame - i;
    return i;
}

void MotCompRot(const sMpsMotion *m, const sMpsCompMotion *c, float frame, float q[4])
{
    const uchar *d = Channel(m, c, 16);
    float a[4], b[4], t, dot, s1, s2;
    int i, k;

    q[0] = 1;
    q[1] = q[2] = q[3] = 0;
    if (d == NULL)
        return;
    i = Frame(m, frame, &t);
    for (k = 0; k < 4; ++k)
        a[k] = LEFloat(d + i * 16 + k * 4);
    if (t == 0) {
        memcpy(q, a, sizeof(a));
        return;
    }
    for (k = 0; k < 4; ++k)
        b[k] = LEFloat(d + (i + 1) * 16 + k * 4);
    // quat_slerp, the shorter arc.
    dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (dot < 0) {
        dot = -dot;
        for (k = 0; k < 4; ++k)
            b[k] = -b[k];
    }
    if (1.0f - dot > 1e-4f) {
        float omega = acosf(dot), so = sinf(omega);

        s1 = sinf((1 - t) * omega) / so;
        s2 = sinf(t * omega) / so;
    } else {
        s1 = 1 - t;
        s2 = t;
    }
    for (k = 0; k < 4; ++k)
        q[k] = s1 * a[k] + s2 * b[k];
}

void MotCompXlat(const sMpsMotion *m, const sMpsCompMotion *c, float frame, mxs_vector *v)
{
    const uchar *d = Channel(m, c, 12);
    float t;
    int i;

    v->x = v->y = v->z = 0;
    if (d == NULL)
        return;
    i = Frame(m, frame, &t);
    v->x = LEFloat(d + i * 12);
    v->y = LEFloat(d + i * 12 + 4);
    v->z = LEFloat(d + i * 12 + 8);
    if (t != 0) {
        v->x += (LEFloat(d + (i + 1) * 12) - v->x) * t;
        v->y += (LEFloat(d + (i + 1) * 12 + 4) - v->y) * t;
        v->z += (LEFloat(d + (i + 1) * 12 + 8) - v->z) * t;
    }
}
