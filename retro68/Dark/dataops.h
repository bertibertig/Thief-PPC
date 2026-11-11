// Thief PPC: src\object\dataops.h: a property's value (sDatum) and the
// operations a store uses on it (IDataOps), in DromEd 1.37's vtable order
// (no ReadVersion slot yet), plus the stream the value is saved to.
#ifndef DATAOPS_H
#define DATAOPS_H

#include "comtools.h"

DECLARE_LG_GUID(IID_IDataOps);
DECLARE_LG_GUID(IID_IDataOpsFile);

// Four bytes: an integer, a float's bits or a pointer to the value.
struct sDatum {
    void *value;

    sDatum() : value(0) {}
    sDatum(void *v) : value(v) {}
    sDatum(int v) : value((void *)(long)v) {}
    operator void *() const { return value; }
};

inline sDatum FloatDatum(float value)
{
    sDatum datum;

    memcpy(&datum.value, &value, sizeof(value));
    return datum;
}

inline float DatumFloat(sDatum datum)
{
    float value;

    memcpy(&value, &datum.value, sizeof(value));
    return value;
}

typedef ulong eDataOpSeek;
enum {
    kDataOpSeekFromStart = 0,
    kDataOpSeekFromHere = 1,
    kDataOpSeekFromEnd = 2
};

// Vtable slots 0x0C..0x18.
struct IDataOpsFile : public IUnknown {
    virtual long Read(void *buffer, int length) = 0;
    virtual long Write(const void *buffer, int length) = 0;
    virtual HRESULT Seek(eDataOpSeek mode, ulong where) = 0;
    virtual ulong Tell() = 0;
};

// Vtable slots 0x0C..0x28. Version goes into the low word of the
// property block's version; Read gets it back (for the fixed-size ops it
// is the size of the value when it was saved).
struct IDataOps : public IUnknown {
    virtual sDatum New() = 0;
    virtual sDatum CopyNew(sDatum value) = 0;
    virtual HRESULT Delete(sDatum value) = 0;
    virtual HRESULT Copy(sDatum *target, sDatum source) = 0;
    virtual long BlockSize(sDatum value) = 0;
    virtual int Version() = 0;
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int version) = 0;
    virtual HRESULT Write(sDatum value, IDataOpsFile *file) = 0;
};

#endif
