// Thief PPC: x:\prj\tech\libsrc\namedres\storezip.cpp (read side).
//
// The archive's central directory is read once (cZipStorage constructor);
// folders become cZipSubstorage objects, files cNamedZipStream records.
// The zip end record is expected at the very end of the file (no archive
// comment), as in the original. Enumeration, the content iterator and the
// store manager hooks follow with the resource manager (storeman, Phase 1
// later); they are marked below.

#include "storezip.h"

#include <ctype.h>

#include "pathutil.h"

static int SameName(const char *left, const char *right)
{
    for (; *left && *right; ++left, ++right) {
        if (tolower((uchar)*left) != tolower((uchar)*right))
            return 0;
    }
    return *left == *right;
}

static ulong ReadLE32(const uchar *bytes)
{
    return (ulong)bytes[0] | ((ulong)bytes[1] << 8) | ((ulong)bytes[2] << 16) | ((ulong)bytes[3] << 24);
}

static ushort ReadLE16(const uchar *bytes)
{
    return (ushort)(bytes[0] | (bytes[1] << 8));
}

// Dromed.exe 0x0064ACC0
cNamedZipStream::cNamedZipStream(const char *name, ulong compressedSize, ulong size, ulong headerOffset,
                                 ushort method)
    : m_nCompressedSize(compressedSize), m_nSize(size), m_nHeaderOffset(headerOffset), m_nMethod(method),
      m_pNext(NULL)
{
    m_pszName = (char *)f_malloc(strlen(name) + 1);
    strcpy(m_pszName, name);
}

cNamedZipStream::~cNamedZipStream()
{
    f_free(m_pszName);
}

// Dromed.exe 0x0064AD00
cZipSubstorage::cZipSubstorage(IStore *parent, const char *name)
    : m_nRefs(1), m_pszName(NULL), m_pszFullPath(NULL), m_pParent(NULL), m_pTopZip(NULL),
      m_pSubstorages(NULL), m_pNextSibling(NULL), m_pStreams(NULL)
{
    if (name != NULL)
        GetNormalizedPath(name, &m_pszName);
    // SetParent (IStoreHierarchy): the parent is not referenced; it owns
    // this storage.
    m_pParent = parent;
}

// Dromed.exe 0x0064AE00
cZipSubstorage::~cZipSubstorage()
{
    while (m_pStreams != NULL) {
        cNamedZipStream *next = m_pStreams->m_pNext;

        delete m_pStreams;
        m_pStreams = next;
    }
    while (m_pSubstorages != NULL) {
        cZipSubstorage *next = m_pSubstorages->m_pNextSibling;

        m_pSubstorages->Release();
        m_pSubstorages = next;
    }
    f_free(m_pszName);
    f_free(m_pszFullPath);
}

// Dromed.exe 0x0064DA30 (cStorageBase)
long cZipSubstorage::QueryInterface(const void *, void **object)
{
    *object = this;
    AddRef();
    return 0;
}

// Dromed.exe 0x0064DAD0 (cStorageBase)
ulong cZipSubstorage::AddRef()
{
    return ++m_nRefs;
}

// Dromed.exe 0x0064DAE0 (cStorageBase)
ulong cZipSubstorage::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

const char *cZipSubstorage::GetName()
{
    return m_pszName;
}

// Dromed.exe 0x0064AFA0: the parent's path and this storage's name.
const char *cZipSubstorage::GetFullPathName()
{
    if (m_pszFullPath == NULL) {
        const char *parent = m_pParent ? m_pParent->GetFullPathName() : "";
        const char *name = m_pszName ? m_pszName : "";

        m_pszFullPath = (char *)f_malloc(strlen(parent) + strlen(name) + 1);
        strcpy(m_pszFullPath, parent);
        strcat(m_pszFullPath, name);
    }
    return m_pszFullPath;
}

// Dromed.exe 0x0064B0C0 / 0x0064B2D0: not reconstructed yet (the resource
// manager's search paths need them).
void cZipSubstorage::EnumerateLevel(tStoreLevelCallback, int, int, void *)
{
    CriticalMsg("cZipSubstorage::EnumerateLevel not reconstructed", __FILE__, __LINE__);
}

void cZipSubstorage::EnumerateStreams(tStoreLevelCallback, int, int, void *)
{
    CriticalMsg("cZipSubstorage::EnumerateStreams not reconstructed", __FILE__, __LINE__);
}

cZipSubstorage *cZipSubstorage::FindSubstorage(const char *top)
{
    cZipSubstorage *storage;

    for (storage = m_pSubstorages; storage != NULL; storage = storage->m_pNextSibling) {
        if (SameName(storage->m_pszName, top))
            return storage;
    }
    return NULL;
}

// Dromed.exe 0x0064B400. A name the archive does not hold is asked of the
// store manager in the original (a directory overlaying the archive); that
// part follows with storeman.
IStore *cZipSubstorage::GetSubstorage(const char *path, int)
{
    char top[0x220];
    const char *rest;
    IStore *store;

    if (path == NULL || *path == 0)
        return NULL;
    GetPathTop(path, top, &rest);
    store = FindSubstorage(top);
    if (store == NULL) {
        if (strcmp(top, "..\\") == 0) {
            store = m_pParent;
            if (store == NULL)
                return NULL;
        } else if (strcmp(top, ".\\") == 0) {
            store = this;
        } else {
            return NULL;
        }
    }
    store->AddRef();
    if (*rest == 0)
        return store;
    {
        IStore *found = store->GetSubstorage(rest, 0);

        store->Release();
        return found;
    }
}

// Dromed.exe 0x0064B720
IStore *cZipSubstorage::GetParent()
{
    if (m_pParent != NULL)
        m_pParent->AddRef();
    return m_pParent;
}

void cZipSubstorage::Slot24(void *)
{
}

int cZipSubstorage::Slot28()
{
    return 1;
}

cNamedZipStream *cZipSubstorage::FindStream(const char *name)
{
    cNamedZipStream *stream;

    for (stream = m_pStreams; stream != NULL; stream = stream->m_pNext) {
        if (SameName(stream->m_pszName, name))
            return stream;
    }
    return NULL;
}

// Dromed.exe 0x0064B750
int cZipSubstorage::StreamExists(const char *name)
{
    if (name == NULL)
        CriticalMsg("cZipSubstorage::StreamExists() -- null name", __FILE__, 0x228);
    return FindStream(name) != NULL;
}

// Dromed.exe 0x0064B7D0: record = the 46-byte central directory entry.
void cZipSubstorage::AddStream(const char *name, const uchar *record)
{
    cNamedZipStream *stream;

    if (name == NULL)
        CriticalMsg("cZipSubstorage::AddStream() -- null name", __FILE__, 0x238);
    if (FindStream(name) != NULL)
        CriticalMsg("cZipSubstorage::AddStream() -- added stream twice", __FILE__, 0x23A);
    stream = new cNamedZipStream(name, ReadLE32(record + 0x14), ReadLE32(record + 0x18), ReadLE32(record + 0x2A),
                                 ReadLE16(record + 0x0A));
    stream->m_pNext = m_pStreams;
    m_pStreams = stream;
}

// Dromed.exe 0x0064B8A0
IStoreStream *cZipSubstorage::OpenStream(const char *name, uint)
{
    cNamedZipStream *info;
    IStoreStream *stream;

    if (name == NULL)
        CriticalMsg("cZipSubstorage::OpenStream() -- null name", __FILE__, 0x250);
    info = FindStream(name);
    if (info == NULL)
        return NULL;
    stream = new cZipStream(this, m_pTopZip, info);
    stream->SetName(name);
    if (stream->Open())
        return stream;
    stream->Release();
    return NULL;
}

// Dromed.exe 0x0064B970 / 0x0064B9F0 / 0x0064BAC0: the content iterator,
// not reconstructed yet.
void *cZipSubstorage::BeginContents(const char *, uint)
{
    CriticalMsg("cZipSubstorage::BeginContents not reconstructed", __FILE__, __LINE__);
    return NULL;
}

int cZipSubstorage::Next(void *, char *)
{
    return 0;
}

void cZipSubstorage::EndContents(void *)
{
}

void cZipSubstorage::GetCanonPath(char **path)
{
    const char *full = GetFullPathName();

    *path = (char *)f_malloc(strlen(full) + 1);
    strcpy(*path, full);
}

// Dromed.exe 0x0064B5D0: the substorage for "a\b\" (created as needed),
// with a reference for the caller.
cZipSubstorage *cZipSubstorage::MakeSubstorage(const char *path)
{
    char top[32];
    const char *rest;
    cZipSubstorage *storage;

    if (path == NULL)
        CriticalMsg("cZipStorage::MakeSubstorage() -- null path", __FILE__, 0x1DA);
    if (*path == 0)
        CriticalMsg("cZipStorage::MakeSubstorage() -- empty path", __FILE__, 0x1DC);
    GetPathTop(path, top, &rest);
    storage = FindSubstorage(top);
    if (storage == NULL) {
        storage = new cZipSubstorage(this, top);
        storage->SetTopZip(m_pTopZip);
        storage->m_pNextSibling = m_pSubstorages;
        m_pSubstorages = storage;
    }
    if (*rest != 0)
        return storage->MakeSubstorage(rest);
    storage->AddRef();
    return storage;
}

// Dromed.exe 0x0064BEF0
cZipStorage::cZipStorage(IStore *parent, IStoreStream *stream, const char *name)
    : cZipSubstorage(parent, name), m_pStream(stream)
{
    uchar end[22], record[46];
    long size;
    ushort count;

    if (parent == NULL)
        CriticalMsg("Creating zip storage without parent", __FILE__, __LINE__);
    if (stream == NULL)
        CriticalMsg("Creating zip storage without stream", __FILE__, __LINE__);
    if (name == NULL)
        CriticalMsg("Creating zip storage without name", __FILE__, __LINE__);
    m_pStream->AddRef();
    m_pTopZip = this;
    size = m_pStream->GetSize() - 22;
    if (size == 0)
        CriticalMsg("Zip file too small!", __FILE__, 0x39B);
    if (!m_pStream->SetPos(size))
        CriticalMsg("Couldn't go to the start of zipfile directory!", __FILE__, 0x39D);
    m_pStream->Read(22, (char *)end);
    m_pStream->SetPos((long)ReadLE32(end + 16));
    for (count = ReadLE16(end + 10); count != 0; --count) {
        ushort nameLength, extraLength, commentLength;
        char *fullName;

        m_pStream->Read(46, (char *)record);
        if (ReadLE32(record) != 0x02014B50)
            CriticalMsg("Zip directory record with bad signature!", __FILE__, 0x3B6);
        nameLength = ReadLE16(record + 28);
        extraLength = ReadLE16(record + 30);
        commentLength = ReadLE16(record + 32);
        fullName = (char *)f_malloc((size_t)nameLength + 1);
        m_pStream->Read(nameLength, fullName);
        fullName[nameLength] = 0;
        m_pStream->SetPos(m_pStream->GetPos() + extraLength + commentLength);
        if (record[38] & 0x10) {
            // A folder entry (MS-DOS directory attribute).
            MakeSubstorage(fullName)->Release();
        } else {
            char path[0x224], file[0x24];

            if (!PathAndName(fullName, path, file)) {
                AddStream(file, record);
            } else {
                cZipSubstorage *storage = MakeSubstorage(path);

                if (storage == NULL)
                    CriticalMsg(LogFmt("Couldn't create zip substorage %s", path), __FILE__, 0x3CF);
                storage->AddStream(file, record);
                storage->Release();
            }
        }
        f_free(fullName);
    }
}

// Dromed.exe 0x0064C160
cZipStorage::~cZipStorage()
{
    m_pStream->Close();
    m_pStream->Release();
    m_pStream = NULL;
}

// Dromed.exe 0x0064C1A0
IStoreStream *cZipStorage::ReadyStreamAt(long headerOffset)
{
    uchar header[30];

    m_pStream->SetPos(headerOffset);
    m_pStream->Read(30, (char *)header);
    if (ReadLE32(header) != 0x04034B50)
        CriticalMsg("Zip file header with bad signature!", __FILE__, 0x3F7);
    m_pStream->SetPos(m_pStream->GetPos() + ReadLE16(header + 26) + ReadLE16(header + 28));
    m_pStream->AddRef();
    return m_pStream;
}
