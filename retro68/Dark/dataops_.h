// Thief PPC: src\object\dataops_.h and dataops.cpp: the data ops the
// property stores use: plain 4-byte values (cSimpleDataOps), fixed-size
// blocks (cFixedSizeDataOps), value classes (cClassDataOps<T>), the
// forwarding ops of the generic stores (cDelegatingDataOps), and the tag
// file seen as an IDataOpsFile (cDataOpsTagFile).
//
// Port addition: values are saved little-endian, so the ops of a block
// carry its field layout (DataOpsSwapLE) and swap it after reading and
// around writing. A layout is a list of fields, each an optional count
// and a size letter: b byte, w 16 bits, l 32 bits (ints, floats), q 64
// bits; "3l" is a vector, "16b" a label. NULL leaves the block as read.
#ifndef DATAOPS__H
#define DATAOPS__H

#include "dataops.h"
#include "tagfile.h"

// Converts a block between little-endian and the host's byte order in
// place (the same operation both ways; nothing on a little-endian host).
void DataOpsSwapLE(void *data, int size, const char *layout);

// The COM part of every data ops: a reference count that starts at 1.
// The engine's ops are static (gOps), so the count never reaches zero.
class cBaseDataOps : public IDataOps {
public:
    cBaseDataOps() : m_nRefs(1) {}
    virtual ~cBaseDataOps() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

    // Dromed.exe 0x004283E0: deletes the ops.
    virtual void OnFinalRelease() { delete this; }

private:
    ulong m_nRefs;
};

// Values that fit in the datum (vtable 0x006707F0).
class cSimpleDataOps : public cBaseDataOps {
public:
    virtual sDatum New() { return sDatum(); }                  // Dromed.exe 0x004147B0
    virtual sDatum CopyNew(sDatum value) { return value; }      // Dromed.exe 0x004147C0
    virtual HRESULT Delete(sDatum) { return S_OK; }             // folded, a plain S_OK
    virtual HRESULT Copy(sDatum *target, sDatum source)         // Dromed.exe 0x004147D0
    {
        *target = source;
        return S_OK;
    }
    virtual long BlockSize(sDatum) { return -1; }               // Dromed.exe 0x004147E0
    virtual int Version() { return 4; }                         // Dromed.exe 0x004147F0
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int version);
    virtual HRESULT Write(sDatum value, IDataOpsFile *file);
    virtual void OnFinalRelease() {}
};

// A block of size bytes (vtable 0x00686B88). Version is the size.
class cFixedSizeDataOps : public cBaseDataOps {
public:
    cFixedSizeDataOps(int size, const char *layout = NULL) : m_nSize(size), m_pszLayout(layout) {}

    virtual sDatum New();
    virtual sDatum CopyNew(sDatum value);
    virtual HRESULT Delete(sDatum value);
    virtual HRESULT Copy(sDatum *target, sDatum source);
    virtual long BlockSize(sDatum value);
    virtual int Version() { return m_nSize; }
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int version);
    virtual HRESULT Write(sDatum value, IDataOpsFile *file);

protected:
    int m_nSize;               // +0x08
    const char *m_pszLayout;   // port
};

enum {
    // cClassDataOps: New clears the value.
    kDataOpsZeroNew = 1
};

// A value of class T made with new (Label 0x00687360, mxs_vector
// 0x00687398 in Dromed.exe; one instance of these functions per T).
template <class T>
class cClassDataOps : public cBaseDataOps {
public:
    cClassDataOps(ulong flags = kDataOpsZeroNew, const char *layout = NULL)
        : m_Flags(flags), m_pszLayout(layout)
    {
    }

    // e.g. Dromed.exe 0x00489380
    virtual sDatum New()
    {
        T *value = new T;

        if (m_Flags & kDataOpsZeroNew)
            memset(value, 0, sizeof(T));
        return sDatum(value);
    }
    virtual sDatum CopyNew(sDatum value)
    {
        T *copy = new T;

        *copy = *(T *)value.value;
        return sDatum(copy);
    }
    // e.g. Dromed.exe 0x0041F1A0
    virtual HRESULT Delete(sDatum value)
    {
        delete (T *)value.value;
        return S_OK;
    }
    virtual HRESULT Copy(sDatum *target, sDatum source)
    {
        *(T *)target->value = *(T *)source.value;
        return S_OK;
    }
    virtual long BlockSize(sDatum) { return sizeof(T); }
    virtual int Version() { return sizeof(T); }
    // e.g. Dromed.exe 0x005C1010: version is the size the value had when
    // it was saved; at most sizeof(T) bytes of it are kept.
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int version)
    {
        char *buffer = new char[version];
        int size = version < (int)sizeof(T) ? version : (int)sizeof(T);

        file->Read(buffer, version);
        if (value->value == NULL)
            *value = New();
        DataOpsSwapLE(buffer, size, m_pszLayout);
        memcpy(value->value, buffer, size);
        delete[] buffer;
        return S_OK;
    }
    virtual HRESULT Write(sDatum value, IDataOpsFile *file)
    {
        T copy = *(T *)value.value;

        DataOpsSwapLE(&copy, sizeof(T), m_pszLayout);
        file->Write(&copy, sizeof(T));
        return S_OK;
    }
    virtual void OnFinalRelease() {}

protected:
    ulong m_Flags;             // +0x08
    const char *m_pszLayout;   // port
};

// The ops member of the generic stores: forwards to the ops the property
// sets (SetOps). It lives inside the store and is not reference counted
// on its own.
class cDelegatingDataOps : public IDataOps {
public:
    cDelegatingDataOps() : m_pOps(NULL) {}
    ~cDelegatingDataOps() { SafeRelease(m_pOps); }

    void SetOps(IDataOps *ops)
    {
        if (ops == NULL)
            CriticalMsg("ops", "r:\\prj\\campatch\\skup\\campatch\\src\\dataops_.h", 0xBD);
        ops->AddRef();
        SafeRelease(m_pOps);
        m_pOps = ops;
    }
    IDataOps *GetOps() { return m_pOps; }

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOps->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return 1; }
    virtual ULONG Release() { return 1; }

    virtual sDatum New() { return m_pOps->New(); }
    virtual sDatum CopyNew(sDatum value) { return m_pOps->CopyNew(value); }
    virtual HRESULT Delete(sDatum value) { return m_pOps->Delete(value); }
    virtual HRESULT Copy(sDatum *target, sDatum source) { return m_pOps->Copy(target, source); }
    virtual long BlockSize(sDatum value) { return m_pOps->BlockSize(value); }
    virtual int Version() { return m_pOps->Version(); }
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int version) { return m_pOps->Read(value, file, version); }
    virtual HRESULT Write(sDatum value, IDataOpsFile *file) { return m_pOps->Write(value, file); }

private:
    IDataOps *m_pOps;          // +0x08 of the ops (+0x14 of the store)
};

// The current block of a tag file (vtable 0x00686B60; on the stack of
// cStoredProperty::Save/Load).
class cDataOpsTagFile : public IDataOpsFile {
public:
    cDataOpsTagFile(ITagFile *file) : m_pFile(file) {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return 1; }
    virtual ULONG Release() { return 1; }

    virtual long Read(void *buffer, int length);
    virtual long Write(const void *buffer, int length);
    virtual HRESULT Seek(eDataOpSeek mode, ulong where);
    virtual ulong Tell();

private:
    ITagFile *m_pFile;         // +0x08
};

#endif
