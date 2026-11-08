// Thief PPC: x:\prj\tech\libsrc\namedres\filestrm: a stream on a plain file.
#ifndef FILESTRM_H
#define FILESTRM_H

#include <stdio.h>

#include "storeapi.h"

class cFileStream : public IStoreStream {
public:
    cFileStream(IStore *store);
    virtual ~cFileStream();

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
    ulong m_nRefs;      // +0x04
    IStore *m_pStore;   // +0x08
    FILE *m_pFile;      // +0x0C
    char *m_pFileSpec;  // +0x10 (a cFileSpec in the original)
    long m_nPos;        // +0x14
    int m_nOpenCount;   // +0x18

    // Port: the read cache (see filestrm.cpp).
    long ReadRaw(long position, long bytes, char *buffer);
    long m_nFilePos;    // where m_pFile stands, -1 unknown
    char *m_pCache;
    long m_nCacheStart;
    long m_nCacheLength;
};

#endif
