// Thief PPC: x:\prj\tech\libsrc\namedres\filestrm.cpp.
//
// The original keeps the name as a cFileSpec (cpptools): the store's full
// path joined with the stream name. The port keeps the joined string
// (FileSpecJoin) until cpptools is reconstructed; the files are opened
// with the C library as in the original, through the port's Windows path
// mapping (thief_crt.h).

#include "filestrm.h"

#include "thief_crt.h"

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
    : m_nRefs(1), m_pStore(store), m_pFile(NULL), m_pFileSpec(NULL), m_nPos(0), m_nOpenCount(0)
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
        m_nPos = 0;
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
    if (m_pFile == NULL)
        return 0;
    m_nPos = position;
    return fseek(m_pFile, position, SEEK_SET) == 0;
}

// Dromed.exe 0x0064E900
long cFileStream::GetPos()
{
    return m_nPos;
}

// Dromed.exe 0x0064E910
long cFileStream::ReadAbs(long start, long end, char *buffer)
{
    size_t bytes;

    if (m_pFile == NULL || fseek(m_pFile, start, SEEK_SET) != 0)
        return -1;
    bytes = fread(buffer, 1, (size_t)(end + 1 - start), m_pFile);
    m_nPos = (long)bytes + start;
    return (long)bytes;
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
    size_t read;

    if (m_pFile == NULL || bytes <= 0)
        return -1;
    fseek(m_pFile, m_nPos, SEEK_SET);
    read = fread(buffer, 1, (size_t)bytes, m_pFile);
    m_nPos = ftell(m_pFile);
    return (long)read;
}

// Dromed.exe 0x0064EA70
short cFileStream::Getc()
{
    if (m_pFile == NULL)
        return -1;
    ++m_nPos;
    return (short)fgetc(m_pFile);
}

// Dromed.exe 0x0064EAA0
void cFileStream::ReadBlocks(void *buffer, long blockSize, tStoreStreamBlockCallback callback, void *data)
{
    long block = 0;
    int done = 0;

    if (m_pFile == NULL)
        return;
    fseek(m_pFile, m_nPos, SEEK_SET);
    do {
        long read = (long)fread(buffer, 1, (size_t)blockSize, m_pFile);

        if (read < blockSize)
            done = 1;
        if (callback != NULL) {
            blockSize = callback(buffer, read, block, data);
            if (blockSize < 1)
                done = 1;
        }
        ++block;
    } while (!done);
    m_nPos = ftell(m_pFile);
}

// Dromed.exe 0x0064EB50: cFileSpec::GetModificationTime. Not used by the
// game's resource paths yet.
ulong cFileStream::LastModified()
{
    return 0;
}
