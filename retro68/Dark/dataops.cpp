// Thief PPC: src\object\dataops.cpp: the fixed-size data ops, the tag
// file as an IDataOpsFile, and the port's byte-order layouts.

#include "dataops_.h"

// Port: see dataops_.h.
void DataOpsSwapLE(void *data, int size, const char *layout)
{
#if defined(__BIG_ENDIAN__) || (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    uchar *bytes = (uchar *)data, *end = bytes + size, swap;
    int count, width, i;

    if (layout == NULL)
        return;
    while (*layout != '\0' && bytes < end) {
        count = 0;
        while (*layout >= '0' && *layout <= '9')
            count = count * 10 + *layout++ - '0';
        if (count == 0)
            count = 1;
        switch (*layout++) {
        case 'w':
            width = 2;
            break;
        case 'l':
            width = 4;
            break;
        case 'q':
            width = 8;
            break;
        default:
            width = 1;
            break;
        }
        for (; count > 0 && bytes + width <= end; --count, bytes += width) {
            for (i = 0; i < width / 2; ++i) {
                swap = bytes[i];
                bytes[i] = bytes[width - 1 - i];
                bytes[width - 1 - i] = swap;
            }
        }
    }
#else
    (void)data;
    (void)size;
    (void)layout;
#endif
}

HRESULT cBaseDataOps::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IDataOps) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

ULONG cBaseDataOps::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    OnFinalRelease();
    return 0;
}

// Dromed.exe 0x00414800: four bytes into the datum, whatever the version.
HRESULT cSimpleDataOps::Read(sDatum *value, IDataOpsFile *file, int)
{
    if (file->Read(&value->value, 4) != 4)
        return E_FAIL;
    DataOpsSwapLE(&value->value, 4, "l");
    return S_OK;
}

// Dromed.exe 0x00414820
HRESULT cSimpleDataOps::Write(sDatum value, IDataOpsFile *file)
{
    DataOpsSwapLE(&value.value, 4, "l");
    return file->Write(&value.value, 4) != 4 ? E_FAIL : S_OK;
}

HRESULT cDataOpsTagFile::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IDataOpsFile) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x004E66E0
long cDataOpsTagFile::Read(void *buffer, int length)
{
    return m_pFile->Read((char *)buffer, length);
}

// Dromed.exe 0x004E6700
long cDataOpsTagFile::Write(const void *buffer, int length)
{
    return m_pFile->Write((const char *)buffer, length);
}

// Dromed.exe 0x004E6720: the seek modes map one to one (table 0x006D3938).
HRESULT cDataOpsTagFile::Seek(eDataOpSeek mode, ulong where)
{
    return m_pFile->Seek(where, (TagFileSeekMode)mode);
}

// Dromed.exe 0x004E6750
ulong cDataOpsTagFile::Tell()
{
    return m_pFile->Tell();
}

// Dromed.exe 0x004E6760: a cleared block.
sDatum cFixedSizeDataOps::New()
{
    void *block = operator new(m_nSize);

    memset(block, 0, m_nSize);
    return sDatum(block);
}

// Dromed.exe 0x004E67A0
sDatum cFixedSizeDataOps::CopyNew(sDatum value)
{
    sDatum copy = New();

    Copy(&copy, value);
    return copy;
}

// Dromed.exe 0x004E67D0
HRESULT cFixedSizeDataOps::Delete(sDatum value)
{
    operator delete(value.value);
    return S_OK;
}

// Dromed.exe 0x004E67F0
HRESULT cFixedSizeDataOps::Copy(sDatum *target, sDatum source)
{
    if (target->value != source.value)
        memcpy(target->value, source.value, m_nSize);
    return S_OK;
}

// Dromed.exe 0x004E6820
long cFixedSizeDataOps::BlockSize(sDatum)
{
    return m_nSize;
}

// Dromed.exe 0x004E6830: version is the size of the saved block; at most
// m_nSize bytes of it are kept.
HRESULT cFixedSizeDataOps::Read(sDatum *value, IDataOpsFile *file, int version)
{
    void *buffer;
    int size;

    if (value->value == NULL)
        *value = New();
    buffer = operator new(version);
    file->Read(buffer, version);
    size = m_nSize < version ? m_nSize : version;
    DataOpsSwapLE(buffer, size, m_pszLayout);
    memcpy(value->value, buffer, size);
    operator delete(buffer);
    return S_OK;
}

// Dromed.exe 0x004E68A0
HRESULT cFixedSizeDataOps::Write(sDatum value, IDataOpsFile *file)
{
    void *buffer = value.value;
    long written;

    if (m_pszLayout != NULL) {
        buffer = operator new(m_nSize);
        memcpy(buffer, value.value, m_nSize);
        DataOpsSwapLE(buffer, m_nSize, m_pszLayout);
    }
    written = file->Write(buffer, m_nSize);
    if (buffer != value.value)
        operator delete(buffer);
    return written != m_nSize ? E_FAIL : S_OK;
}
