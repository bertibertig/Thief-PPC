// Thief PPC: x:\prj\tech\libsrc\namedres\storezip and zipstrm: a .crf
// (zip) archive as a storage. cZipStorage reads the central directory; each
// folder in the archive is a cZipSubstorage; each file a cNamedZipStream
// record, opened as a cZipStream that inflates the whole entry into memory.
//
// The original keeps the substorages and stream records in cHashSet tables
// (cpptools, cStorageHashByName/cStreamHashByName) and registers storages
// with the store manager (storeman). The port keeps singly linked lists
// with the same case-insensitive name lookup until cpptools and storeman
// are reconstructed.
#ifndef STOREZIP_H
#define STOREZIP_H

#include "storeapi.h"

class cZipStorage;

// The central directory record of one file (storezip.cpp,
// cNamedZipStream::cNamedZipStream 0x0064ACC0).
struct cNamedZipStream {
    cNamedZipStream(const char *name, ulong compressedSize, ulong size, ulong headerOffset,
                    ushort method);
    ~cNamedZipStream();

    char *m_pszName;
    ulong m_nCompressedSize;    // +0x08
    ulong m_nSize;              // +0x0C
    ulong m_nHeaderOffset;      // +0x10 local file header
    ushort m_nMethod;           // +0x14 0 stored, 8 deflated, 10 imploded
    cNamedZipStream *m_pNext;
};

class cZipSubstorage : public IStore {
public:
    cZipSubstorage(IStore *parent, const char *name);
    virtual ~cZipSubstorage();

    long QueryInterface(const void *iid, void **object);
    ulong AddRef();
    ulong Release();
    const char *GetName();
    const char *GetFullPathName();
    void EnumerateLevel(tStoreLevelCallback callback, int recurse, int, void *data);
    void EnumerateStreams(tStoreLevelCallback callback, int recurse, int, void *data);
    IStore *GetSubstorage(const char *path, int create);
    IStore *GetParent();
    void Slot24(void *);
    int Slot28();
    int StreamExists(const char *name);
    IStoreStream *OpenStream(const char *name, uint flags);
    void *BeginContents(const char *pattern, uint flags);
    int Next(void *cookie, char *name);
    void EndContents(void *cookie);
    void GetCanonPath(char **path);

protected:
    friend class cZipStorage;

    cZipSubstorage *MakeSubstorage(const char *path);
    void AddStream(const char *name, const uchar *record);
    void SetTopZip(cZipStorage *top) { m_pTopZip = top; }
    cNamedZipStream *FindStream(const char *name);
    cZipSubstorage *FindSubstorage(const char *top);

    ulong m_nRefs;
    char *m_pszName;            // +0x10 normalized ("german\")
    char *m_pszFullPath;        // built by GetFullPathName
    IStore *m_pParent;          // +0x14
    cZipStorage *m_pTopZip;     // +0x18
    cZipSubstorage *m_pSubstorages; // +0x1C (a hash set in the original)
    cZipSubstorage *m_pNextSibling;
    cNamedZipStream *m_pStreams;    // +0x20 (a hash set in the original)
};

class cZipStorage : public cZipSubstorage {
public:
    cZipStorage(IStore *parent, IStoreStream *stream, const char *name);
    virtual ~cZipStorage();

    // The archive stream positioned at the data of the entry whose local
    // header is at headerOffset, with a reference for the caller.
    IStoreStream *ReadyStreamAt(long headerOffset);

private:
    IStoreStream *m_pStream;    // +0x2C
};

class cZipStream : public IStoreStream {
public:
    cZipStream(IStore *store, cZipStorage *zip, cNamedZipStream *info);
    virtual ~cZipStream();

    long QueryInterface(const void *iid, void **object);
    ulong AddRef();
    ulong Release();
    void SetName(const char *name);
    int Open();
    void Close();
    void GetName(char **name);
    int SetPos(long position);
    long GetPos();
    long ReadAbs(long start, long end, char *buffer);
    long GetSize();
    long Read(long bytes, char *buffer);
    short Getc();
    void ReadBlocks(void *buffer, long blockSize, tStoreStreamBlockCallback callback, void *data);
    ulong LastModified();

private:
    ulong m_nRefs;              // +0x04
    IStore *m_pStore;           // +0x08
    cZipStorage *m_pZip;        // +0x0C
    cNamedZipStream *m_pInfo;   // +0x10
    char *m_pFileSpec;          // +0x14 (a cFileSpec in the original)
    long m_nPos;                // +0x18
    uchar *m_pData;             // +0x1C the inflated entry while open
    int m_nOpenCount;           // +0x20
};

// zipstrm.cpp: inflate a raw Deflate entry of compressedSize bytes from
// stream into buffer (size bytes); the bytes produced, -1 on error.
long ZInflateStreamToMem(IStoreStream *stream, long compressedSize, void *buffer, long size);

#endif
