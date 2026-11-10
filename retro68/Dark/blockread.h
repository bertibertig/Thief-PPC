// Thief PPC: a cursor over a little-endian block read whole into memory
// (port helper, no original counterpart). The original reads its database
// blocks field by field with ITagFile_Read into native structures; the
// port reads the block once and takes each field from it with explicit
// byte order. A read past the end returns zero and clears ok.
#ifndef BLOCKREAD_H
#define BLOCKREAD_H

#include <string.h>

#include "wrdb.h"

struct cBlockReader {
    const uchar *p, *end;
    int ok;

    cBlockReader(const uchar *data, ulong size) : p(data), end(data + size), ok(TRUE) {}

    int Have(ulong n)
    {
        if (ok && (ulong)(end - p) >= n)
            return TRUE;
        ok = FALSE;
        return FALSE;
    }
    ulong U32()
    {
        ulong v;

        if (!Have(4))
            return 0;
        v = (ulong)p[0] | (ulong)p[1] << 8 | (ulong)p[2] << 16 | (ulong)p[3] << 24;
        p += 4;
        return v;
    }
    long S32() { return (long)U32(); }
    ushort U16()
    {
        ushort v;

        if (!Have(2))
            return 0;
        v = (ushort)(p[0] | p[1] << 8);
        p += 2;
        return v;
    }
    uchar U8()
    {
        if (!Have(1))
            return 0;
        return *p++;
    }
    float F32()
    {
        ulong u = U32();
        float f;

        memcpy(&f, &u, 4);
        return f;
    }
    void Vector(mxs_vector *v)
    {
        v->x = F32();
        v->y = F32();
        v->z = F32();
    }
    void Bytes(void *out, ulong n)
    {
        if (!Have(n)) {
            memset(out, 0, n);
            return;
        }
        memcpy(out, p, n);
        p += n;
    }
    void Skip(ulong n)
    {
        if (Have(n))
            p += n;
    }
};

#endif
