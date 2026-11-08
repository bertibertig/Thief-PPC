// Thief PPC: x:\prj\tech\libsrc\namedres\filestrm.cpp.
//
// The original keeps the name as a cFileSpec (cpptools): the store's full
// path joined with the stream name. The port keeps the joined string
// (FileSpecJoin) until cpptools is reconstructed; the files are opened
// with the C library as in the original, through the port's Windows path
// mapping (thief_crt.h).
//
// Port deviation for speed: the original seeks before every Read and asks
// ftell after it, relying on the CRT's buffer. Through Retro68's newlib
// every small read became a File Manager call (the snd.crf directory scan,
// three small reads per entry, took 4.2 s on the PowerBook). The port
// reads the file unbuffered and keeps its own read cache of
// FILESTREAM_CACHE_SIZE bytes; reads at least that large bypass it.

#include "filestrm.h"

#include "thief_crt.h"

#define FILESTREAM_CACHE_SIZE 0x4000

// Port: put the file at m_nPos unless it is there already.
static int SeekTo(FILE *file, long *filePos, long position)
{
    if (*filePos == position)
        return 1;
    if (fseek(file, position, SEEK_SET) != 0) {
        *filePos = -1;
        return 0;
    }
    *filePos = position;
    return 1;
}

// cFilePath(store path) + name, as cFileSpec::GetNameString returns it.
static char *FileSpecJoin(const char *path, const char *name)
{
    size_t pathLength = path ? strlen(path) : 0;
    char *joined = (char *)f_malloc(pathLength + strlen(name) + 2);

    if (pathLength == 0) {
        strcpy(joined, name);
        return joined;
    }
    memcpy(joined, path, pathLength);
    if (path[pathLength - 1] != '\\' && path[pathLength - 1] != ':')
        joined[pathLength++] = '\\';
    strcpy(joined + pathLength, name);
    return joined;
}

// Dromed.exe 0x0064E610
cFileStream::cFileStream(IStore *store)
    : m_nRefs(1), m_pStore(store), m_pFile(NULL), m_pFileSpec(NULL), m_nPos(0), m_nOpenCount(0),
      m_nFilePos(-1), m_pCache(NULL), m_nCacheStart(0), m_nCacheLength(0)
{
    if (store != NULL)
        store->AddRef();
}

// Dromed.exe 0x0064E670
cFileStream::~cFileStream()
{
    if (m_pFile != NULL) {
        char *name;

        GetName(&name);
        CriticalMsg(LogFmt("Destroying stream %s that was not closed", name), __FILE__, 0x37);
        f_free(name);
        fclose(m_pFile);
        m_pFile = NULL;
    }
    if (m_pStore != NULL) {
        m_pStore->Release();
        m_pStore = NULL;
    }
    if (m_pFileSpec != NULL) {
        f_free(m_pFileSpec);
        m_pFileSpec = NULL;
    }
    f_free(m_pCache);
}

// The unaggregated COM base (cCTUnaggregated in the original).
long cFileStream::QueryInterface(const void *, void **object)
{
    *object = this;
    AddRef();
    return 0;
}

ulong cFileStream::AddRef()
{
    return ++m_nRefs;
}

ulong cFileStream::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x0064E710
void cFileStream::SetName(const char *name)
{
    if (name == NULL)
        return;
    if (m_pFileSpec != NULL) {
        f_free(m_pFileSpec);
        m_pFileSpec = NULL;
    }
    m_pFileSpec = FileSpecJoin(m_pStore ? m_pStore->GetFullPathName() : NULL, name);
}

// Dromed.exe 0x0064E7D0
int cFileStream::Open()
{
    if (m_pFile == NULL) {
        char *name;

        if (m_pFileSpec == NULL)
            return 0;
        GetName(&name);
        m_pFile = fopen(name, "rb");
        f_free(name);
        if (m_pFile == NULL)
            return 0;
        setvbuf(m_pFile, NULL, _IONBF, 0);
        m_nPos = 0;
        m_nFilePos = 0;
        m_nCacheLength = 0;
    }
    ++m_nOpenCount;
    return 1;
}

// Dromed.exe 0x0064E840
void cFileStream::Close()
{
    if (m_pFile != NULL && --m_nOpenCount == 0) {
        fclose(m_pFile);
        m_pFile = NULL;
    }
}

// Dromed.exe 0x0064E870
void cFileStream::GetName(char **name)
{
    *name = (char *)f_malloc(strlen(m_pFileSpec) + 1);
    strcpy(*name, m_pFileSpec);
}

// Dromed.exe 0x0064E8D0
int cFileStream::SetPos(long position)
{
    if (m_pFile == NULL || position < 0)
        return 0;
    m_nPos = position;
    return 1;
}

// Dromed.exe 0x0064E900
long cFileStream::GetPos()
{
    return m_nPos;
}

// Port: bytes from the file itself at position, past the cache.
long cFileStream::ReadRaw(long position, long bytes, char *buffer)
{
    long read;

    if (!SeekTo(m_pFile, &m_nFilePos, position))
        return 0;
    read = (long)fread(buffer, 1, (size_t)bytes, m_pFile);
    m_nFilePos = position + read;
    return read;
}

// Dromed.exe 0x0064E910
long cFileStream::ReadAbs(long start, long end, char *buffer)
{
    if (m_pFile == NULL || start < 0)
        return -1;
    m_nPos = start;
    return Read(end + 1 - start, buffer);
}

// Dromed.exe 0x0064E970. Without an open file it opens one to measure.
// (The original leaves the closed FILE * in the member; the port clears it.)
long cFileStream::GetSize()
{
    if (m_pFile != NULL)
        return ThiefFileLength(m_pFile);
    if (m_pFileSpec != NULL) {
        char *name;
        FILE *file;
        long length;

        GetName(&name);
        file = fopen(name, "rb");
        f_free(name);
        if (file != NULL) {
            length = ThiefFileLength(file);
            fclose(file);
            return length;
        }
    }
    return -1;
}

// Dromed.exe 0x0064EA00
long cFileStream::Read(long bytes, char *buffer)
{
    long done = 0;

    if (m_pFile == NULL || bytes <= 0)
        return -1;
    while (bytes > 0) {
        long offset = m_nPos - m_nCacheStart, part;

        if (offset >= 0 && offset < m_nCacheLength) {
            part = m_nCacheLength - offset;
            if (part > bytes)
                part = bytes;
            memcpy(buffer, m_pCache + offset, (size_t)part);
        } else if (bytes >= FILESTREAM_CACHE_SIZE) {
            part = ReadRaw(m_nPos, bytes, buffer);
            if (part <= 0)
                break;
        } else {
            if (m_pCache == NULL && (m_pCache = (char *)f_malloc(FILESTREAM_CACHE_SIZE)) == NULL)
                return ReadRaw(m_nPos, bytes, buffer);
            m_nCacheStart = m_nPos;
            m_nCacheLength = ReadRaw(m_nPos, FILESTREAM_CACHE_SIZE, m_pCache);
            if (m_nCacheLength <= 0) {
                m_nCacheLength = 0;
                break;
            }
            continue;
        }
        m_nPos += part;
        buffer += part;
        bytes -= part;
        done += part;
    }
    return done;
}

// Dromed.exe 0x0064EA70
short cFileStream::Getc()
{
    char c;

    if (m_pFile == NULL)
        return -1;
    if (Read(1, &c) != 1) {
        ++m_nPos;
        return -1;
    }
    return (uchar)c;
}

// Dromed.exe 0x0064EAA0
void cFileStream::ReadBlocks(void *buffer, long blockSize, tStoreStreamBlockCallback callback, void *data)
{
    long block = 0;
    int done = 0;

    if (m_pFile == NULL)
        return;
    do {
        long read = ReadRaw(m_nPos, blockSize, (char *)buffer);

        m_nPos += read;
        if (read < blockSize)
            done = 1;
        if (callback != NULL) {
            blockSize = callback(buffer, read, block, data);
            if (blockSize < 1)
                done = 1;
        }
        ++block;
    } while (!done);
}

// Dromed.exe 0x0064EB50: cFileSpec::GetModificationTime. Not used by the
// game's resource paths yet.
ulong cFileStream::LastModified()
{
    return 0;
}
