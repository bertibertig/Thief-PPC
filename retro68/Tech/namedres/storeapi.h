// Thief PPC: the storage interfaces of x:\prj\tech\libsrc\namedres
// (resource "storages": a directory, a .crf zip archive or a folder inside
// one, and the streams in them). COM-style interfaces as in the original;
// the slot offsets are those of the vtables in Dromed.exe (cZipStorage
// 0x0069B498, cFileStream/cZipStream as called by pcx.cpp and storezip.cpp).
// Names of slots whose callers are not reconstructed yet are marked with
// their offset.
#ifndef STOREAPI_H
#define STOREAPI_H

#include "lg.h"

struct IStore;
struct IStoreManager;

// The callback of ReadBlocks: (buffer, bytes read, block index, data) ->
// size of the next block, <= 0 stops.
typedef long (*tStoreStreamBlockCallback)(void *buffer, long bytes, long block, void *data);

struct IStoreStream {
    virtual long QueryInterface(const void *iid, void **object) = 0;             // 0x00
    virtual ulong AddRef() = 0;                                                  // 0x04
    virtual ulong Release() = 0;                                                 // 0x08
    virtual void SetName(const char *name) = 0;                                  // 0x0C
    virtual int Open() = 0;                                                      // 0x10
    virtual void Close() = 0;                                                    // 0x14
    // A copy of the full name for the caller to f_free.
    virtual void GetName(char **name) = 0;                                       // 0x18
    virtual int SetPos(long position) = 0;                                       // 0x1C
    virtual long GetPos() = 0;                                                   // 0x20
    // Bytes from start to end inclusive (cFileStream reads end - start + 1).
    virtual long ReadAbs(long start, long end, char *buffer) = 0;                // 0x24
    virtual long GetSize() = 0;                                                  // 0x28
    virtual long Read(long bytes, char *buffer) = 0;                             // 0x2C
    virtual short Getc() = 0;                                                    // 0x30
    virtual void ReadBlocks(void *buffer, long blockSize, tStoreStreamBlockCallback callback,
                            void *data) = 0;                                     // 0x34
    virtual ulong LastModified() = 0;                                            // 0x38
};

typedef int (*tStoreLevelCallback)(IStore *store, const char *name, void *data);

struct IStore {
    virtual long QueryInterface(const void *iid, void **object) = 0;             // 0x00
    virtual ulong AddRef() = 0;                                                  // 0x04
    virtual ulong Release() = 0;                                                 // 0x08
    virtual const char *GetName() = 0;                                           // 0x0C
    virtual const char *GetFullPathName() = 0;                                   // 0x10
    virtual void EnumerateLevel(tStoreLevelCallback callback, int recurse, int, void *data) = 0; // 0x14
    virtual void EnumerateStreams(tStoreLevelCallback callback, int recurse, int, void *data) = 0; // 0x18
    // "a\b\c": the substorage a, then b in it, ...; ".." the parent, "." itself.
    virtual IStore *GetSubstorage(const char *path, int create) = 0;             // 0x1C
    virtual IStore *GetParent() = 0;                                             // 0x20
    virtual void Slot24(void *) = 0;                                             // 0x24 (no-op in cZipStorage)
    virtual int Slot28() = 0;                                                    // 0x28 (TRUE in cZipStorage)
    virtual int StreamExists(const char *name) = 0;                              // 0x2C
    // An opened stream (Open done), NULL when it is not there.
    virtual IStoreStream *OpenStream(const char *name, uint flags) = 0;          // 0x30
    virtual void *BeginContents(const char *pattern, uint flags) = 0;            // 0x34
    virtual int Next(void *cookie, char *name) = 0;                              // 0x38
    virtual void EndContents(void *cookie) = 0;                                  // 0x3C
    virtual void GetCanonPath(char **path) = 0;                                  // 0x40
};

// The allocator a resource type loads its data with (IResMemOverride,
// namedres): Alloc at 0x0C, Free at 0x10 (pcx.cpp).
struct IResMemOverride {
    virtual long QueryInterface(const void *iid, void **object) = 0;             // 0x00
    virtual ulong AddRef() = 0;                                                  // 0x04
    virtual ulong Release() = 0;                                                 // 0x08
    virtual void *Alloc(ulong size) = 0;                                         // 0x0C
    virtual void Free(void *block) = 0;                                          // 0x10
};

#endif
