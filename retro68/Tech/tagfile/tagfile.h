// Thief PPC: x:\prj\tech\libsrc\tagfile (tagfile.h, vernum.h): tag files
// (.mis, .gam, .cow, .sav; format in re/formats/tagfile.md). A tag file is
// a set of named blocks; a client opens one block by its tag, checks the
// version, reads it and closes it. COM-style interface; the slot order is
// the one of the ITagFile vtable in Dromed.exe (TagFileRead 0x0069B9xx).
//
// The engine reads and writes block contents with Read/Write/Move as raw
// bytes; the port's readers swap every little-endian field they read
// (TagFileReadLE32 and friends below).
#ifndef TAGFILE_H
#define TAGFILE_H

#include "lg.h"

// vernum.h: a version, major.minor.
struct VersionNum {
    int major;
    int minor;
};
typedef VersionNum TagVersion;

#ifdef __cplusplus
extern "C" {
#endif
// Dromed.exe 0x00652A40: < 0 when left is older than right.
int VersionNumsCompare(const VersionNum *left, const VersionNum *right);
// Dromed.exe 0x00652A10: "major.minor" (minor two digits), static buffer.
const char *VersionNum2String(const VersionNum *version);
#ifdef __cplusplus
}
#endif

// A block's name, zero padded.
struct TagFileTag {
    char label[12];
};

enum TagFileOpenMode {
    kTagOpenRead = 0,
    kTagOpenWrite = 1,
};

enum TagFileSeekMode {
    kTagSeekFromStart = 0,
    kTagSeekFromHere = 1,
    kTagSeekFromEnd = 2,
};

// HRESULTs the tag file returns (E_FAIL is 0x80004005).
#define TAGFILE_OK 0L
#define TAGFILE_E_FAIL ((long)0x80004005L)

struct ITagFileIter;

struct ITagFile {
    virtual long QueryInterface(const void *iid, void **object) = 0;            // 0x00
    virtual ulong AddRef() = 0;                                                 // 0x04
    virtual ulong Release() = 0;                                                // 0x08
    virtual const TagVersion *GetVersion() = 0;                                 // 0x0C
    virtual TagFileOpenMode OpenMode() = 0;                                     // 0x10
    // The block with this tag; version is what the caller understands and
    // receives the block's version. Fails when the block is newer.
    virtual long OpenBlock(const TagFileTag *tag, TagVersion *version) = 0;    // 0x14
    virtual long CloseBlock() = 0;                                              // 0x18
    virtual const TagFileTag *CurrentBlock() = 0;                               // 0x1C
    // Size of a block's data, (ulong)-1 when there is none.
    virtual ulong BlockSize(const TagFileTag *tag) = 0;                         // 0x20
    virtual ITagFileIter *Iterate() = 0;                                        // 0x24
    virtual long Seek(ulong offset, TagFileSeekMode mode) = 0;                  // 0x28
    virtual ulong Tell() = 0;                                                   // 0x2C
    virtual ulong TellFromEnd() = 0;                                            // 0x30
    virtual long Read(char *buffer, int length) = 0;                            // 0x34
    virtual long Write(const char *buffer, int length) = 0;                     // 0x38
    // Read or Write, whichever the file is open for.
    virtual long Move(char *buffer, int length) = 0;                            // 0x3C
    virtual ~ITagFile() {}                                                      // 0x40
};

struct ITagFileIter {
    virtual long QueryInterface(const void *iid, void **object) = 0;            // 0x00
    virtual ulong AddRef() = 0;                                                 // 0x04
    virtual ulong Release() = 0;                                                // 0x08
    virtual long Start() = 0;                                                   // 0x0C
    virtual int Done() = 0;                                                     // 0x10
    virtual long Next() = 0;                                                    // 0x14
    virtual const TagFileTag *Tag() = 0;                                        // 0x18
    virtual ~ITagFileIter() {}                                                  // 0x1C
};

// Dromed.exe 0x006522B0: NULL when the file cannot be opened or is not a
// tag file the engine understands (version 0.1 or older).
ITagFile *TagFileOpen(const char *name, TagFileOpenMode mode);

// The port's field readers for little-endian block contents: each reads
// one value from the open block and returns it in host order.
long TagFileReadLE32(ITagFile *file);
short TagFileReadLE16(ITagFile *file);
float TagFileReadFloat(ITagFile *file);

#endif
