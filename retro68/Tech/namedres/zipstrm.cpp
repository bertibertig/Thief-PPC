// Thief PPC: x:\prj\tech\libsrc\namedres\zipstrm.cpp.
//
// A stream of a .crf entry: Open inflates (or copies) the whole entry into
// memory, reads come from there. PKWARE implode (method 10, PkExplode*
// through a dynamically loaded explode routine) is not used by any Thief
// archive and is left out.

#include "storezip.h"

#include "zlib.h"

#define ZIP_READ_BUFFER 0x10000

// Dromed.exe 0x0064DDF0
static voidpf ZAllocInterface(voidpf, uInt items, uInt size)
{
    return f_malloc(items * size);
}

// Dromed.exe 0x0064DE10
static void ZFreeInterface(voidpf, voidpf block)
{
    f_free(block);
}

// Dromed.exe 0x0064DE20. Port fix: zlib 1.1.x's raw inflate reads one
// byte ahead and returns Z_BUF_ERROR at the end of some streams (in
// obj.crf targetb.bin and compass2.bin) although the output is complete;
// as minizip does, a zero byte follows the last chunk.
long ZInflateStreamToMem(IStoreStream *stream, long compressedSize, void *buffer, long size)
{
    z_stream z;
    uchar *input;
    long chunk, consumed;
    int flush = Z_NO_FLUSH, finished = 0, result;

    if (compressedSize == 0)
        return 0;
    input = (uchar *)f_malloc(ZIP_READ_BUFFER + 1);
    chunk = compressedSize < ZIP_READ_BUFFER ? compressedSize : ZIP_READ_BUFFER;
    chunk = stream->Read(chunk, (char *)input);
    if (chunk == 0) {
        CriticalMsg("Inflating empty file!", __FILE__, 0x13D);
        f_free(input);
        return 0;
    }
    consumed = chunk;
    if (chunk == compressedSize) {
        flush = Z_FINISH;
        input[chunk++] = 0;
    }
    memset(&z, 0, sizeof(z));
    z.next_in = input;
    z.avail_in = (uInt)chunk;
    z.next_out = (Bytef *)buffer;
    z.avail_out = (uInt)size;
    z.zalloc = ZAllocInterface;
    z.zfree = ZFreeInterface;
    z.opaque = NULL;
    result = inflateInit2(&z, -MAX_WBITS);
    if (result != Z_OK)
        CriticalMsg(LogFmt("zlib inflateInit failed with %d", result), __FILE__, 0x156);
    do {
        if (z.avail_in == 0 && consumed < compressedSize) {
            chunk = compressedSize - consumed;
            if (chunk >= ZIP_READ_BUFFER)
                chunk = ZIP_READ_BUFFER;
            chunk = stream->Read(chunk, (char *)input);
            consumed += chunk;
            if (consumed >= compressedSize)
                input[chunk++] = 0;
            z.next_in = input;
            z.avail_in = (uInt)chunk;
        }
        result = inflate(&z, flush);
        if (result == Z_STREAM_END) {
            finished = 1;
        } else if (result != Z_OK) {
            CriticalMsg(LogFmt("zlib inflate returned %d!", result), __FILE__, 0x16D);
            f_free(input);
            return -1;
        } else if (z.avail_out == 0) {
            CriticalMsg("zlib inflate: buffer full before end of stream!", __FILE__, 0x16A);
        }
    } while (!finished);
    inflateEnd(&z);
    f_free(input);
    return size - (long)z.avail_out;
}

// Dromed.exe 0x0064E050
cZipStream::cZipStream(IStore *store, cZipStorage *zip, cNamedZipStream *info)
    : m_nRefs(1), m_pStore(store), m_pZip(zip), m_pInfo(info), m_pFileSpec(NULL), m_nPos(0),
      m_pData(NULL), m_nOpenCount(0)
{
    if (store == NULL)
        CriticalMsg("Creating Zip stream without a storage!", __FILE__, 0x18C);
    if (m_pZip == NULL)
        CriticalMsg("Creating Zip stream without a master storage!", __FILE__, 0x18D);
    if (m_pInfo == NULL)
        CriticalMsg("Creating Zip stream without info!", __FILE__, 0x18E);
    m_pStore->AddRef();
    m_pZip->AddRef();
}

// Dromed.exe 0x0064E110. A stream still open is closed silently.
cZipStream::~cZipStream()
{
    if (m_nOpenCount > 0) {
        f_free(m_pData);
        m_nOpenCount = 0;
        m_pData = NULL;
    }
    if (m_pStore != NULL) {
        m_pStore->Release();
        m_pStore = NULL;
    }
    if (m_pZip != NULL) {
        m_pZip->Release();
        m_pZip = NULL;
    }
    if (m_pFileSpec != NULL) {
        f_free(m_pFileSpec);
        m_pFileSpec = NULL;
    }
}

// Dromed.exe 0x0064DFF0 (any interface of a stream is the stream).
long cZipStream::QueryInterface(const void *, void **object)
{
    *object = this;
    AddRef();
    return 0;
}

ulong cZipStream::AddRef()
{
    return ++m_nRefs;
}

ulong cZipStream::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x0064E190: the store's path joined with the name.
void cZipStream::SetName(const char *name)
{
    const char *path;
    size_t pathLength;

    if (name == NULL)
        CriticalMsg("Setting Zip stream name to null!", __FILE__, 0x1B7);
    if (m_pFileSpec != NULL) {
        f_free(m_pFileSpec);
        m_pFileSpec = NULL;
    }
    path = m_pStore ? m_pStore->GetFullPathName() : "";
    pathLength = strlen(path);
    m_pFileSpec = (char *)f_malloc(pathLength + strlen(name) + 1);
    memcpy(m_pFileSpec, path, pathLength);
    strcpy(m_pFileSpec + pathLength, name);
}

// Dromed.exe 0x0064E260
int cZipStream::Open()
{
    if (m_pData == NULL) {
        IStoreStream *archive;
        long size = -1;

        m_pData = (uchar *)f_malloc(m_pInfo->m_nSize ? m_pInfo->m_nSize : 1);
        if (m_pData == NULL)
            return 0;
        archive = m_pZip->ReadyStreamAt((long)m_pInfo->m_nHeaderOffset);
        if (archive == NULL)
            CriticalMsg("Opening zip stream with no real storage!", __FILE__, 0x1E0);
        if (m_pInfo->m_nMethod == 0)
            size = archive->Read((long)m_pInfo->m_nSize, (char *)m_pData);
        else if (m_pInfo->m_nMethod == 8)
            size = ZInflateStreamToMem(archive, (long)m_pInfo->m_nCompressedSize, m_pData,
                                       (long)m_pInfo->m_nSize);
        if (size != (long)m_pInfo->m_nSize)
            CriticalMsg(LogFmt("Zip stream: expected size of %ld; got %ld", (long)m_pInfo->m_nSize, size),
                        __FILE__, 0x1F7);
        archive->Release();
        m_nPos = 0;
    }
    ++m_nOpenCount;
    return 1;
}

// Dromed.exe 0x0064E360
void cZipStream::Close()
{
    if (m_nOpenCount == 0)
        CriticalMsg("cZipStream closed more than opened!", __FILE__, 0x201);
    if (--m_nOpenCount == 0) {
        f_free(m_pData);
        m_pData = NULL;
    }
}

// Dromed.exe 0x0064E3B0
void cZipStream::GetName(char **name)
{
    *name = (char *)f_malloc(strlen(m_pFileSpec) + 1);
    strcpy(*name, m_pFileSpec);
}

// Dromed.exe 0x0064E410
int cZipStream::SetPos(long position)
{
    if (m_nOpenCount == 0 || (ulong)position >= m_pInfo->m_nSize)
        return 0;
    m_nPos = position;
    return 1;
}

long cZipStream::GetPos()
{
    return m_nPos;
}

// Dromed.exe 0x0064E440. Unlike cFileStream it copies end - start bytes.
long cZipStream::ReadAbs(long start, long end, char *buffer)
{
    long bytes;

    if (m_pData == NULL || m_nOpenCount == 0 || end < start)
        return -1;
    if ((ulong)end >= m_pInfo->m_nSize)
        end = (long)m_pInfo->m_nSize - 1;
    bytes = end - start;
    memmove(buffer, m_pData + start, (size_t)bytes);
    m_nPos = bytes + start;
    return bytes;
}

// Dromed.exe 0x0064E4B0
long cZipStream::GetSize()
{
    return (long)m_pInfo->m_nSize;
}

// Dromed.exe 0x0064E4C0
long cZipStream::Read(long bytes, char *buffer)
{
    ulong position = (ulong)m_nPos, size = m_pInfo->m_nSize;

    if (m_pData == NULL || bytes <= 0 || m_nOpenCount == 0 || position >= size)
        return -1;
    if (position + (ulong)bytes >= size)
        bytes = (long)(size - position);
    memmove(buffer, m_pData + position, (size_t)bytes);
    m_nPos += bytes;
    return bytes;
}

// Dromed.exe 0x0064E520
short cZipStream::Getc()
{
    if (m_pData == NULL || m_nOpenCount == 0 || (ulong)m_nPos >= m_pInfo->m_nSize)
        return -1;
    return m_pData[m_nPos++];
}

// Dromed.exe 0x0064E560
void cZipStream::ReadBlocks(void *buffer, long blockSize, tStoreStreamBlockCallback callback, void *data)
{
    uchar *from, *end;
    long block = 0;

    if (m_pData == NULL || m_nOpenCount == 0 || callback == NULL)
        return;
    from = m_pData + m_nPos;
    end = m_pData + m_pInfo->m_nSize;
    while (from < end) {
        if (from + blockSize >= end)
            blockSize = (long)(end - from);
        memmove(buffer, from, (size_t)blockSize);
        from += blockSize;
        blockSize = callback(buffer, blockSize, block, data);
        if (blockSize < 1)
            break;
        ++block;
    }
    m_nPos = (long)(from - m_pData);
}

// Dromed.exe 0x0064E600: the archive's time (cZipStorage::LastModified).
ulong cZipStream::LastModified()
{
    return 0;
}
