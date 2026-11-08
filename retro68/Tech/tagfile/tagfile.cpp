// Thief PPC: x:\prj\tech\libsrc\tagfile\tagfile.cpp (read side).
//
// TagFileRead opens the file with fopen, checks the header (the marker
// 0xDEADBEEF at 0x10C, file version not newer than 0.1), reads the table
// of contents into a hash set of TagTableEntry records keyed by the tag
// and then serves one open block at a time. The table entries are stored
// swapped to host order here; the original reads them as raw structs.
//
// TagFileWrite (saving) follows with the save games (Phase 6); opening for
// writing returns NULL until then.

#include "tagfile.h"

#include <stdio.h>

#include "hashset.h"
#include "hashfns.h"
#include "thief_crt.h"

// The version of the tag file format this code reads (0x0069B9B0).
static const VersionNum kTagFileVersion = { 0, 1 };

// One table entry: tag, offset of the block header, size of the data.
struct TagTableEntry {
    TagFileTag tag;
    ulong offset;
    ulong size;
};

// TagHashFunctions: the tag's label as a string. The port stops at the
// label's 12 bytes (the original reads on into the offset when a label
// fills all of them; no Thief Gold file has one).
struct TagHashFunctions {
    static uint Hash(const TagFileTag *tag)
    {
        char label[sizeof(tag->label) + 1];

        memcpy(label, tag->label, sizeof(tag->label));
        label[sizeof(tag->label)] = 0;
        return HashString(label);
    }
    static int IsEqual(const TagFileTag *left, const TagFileTag *right)
    {
        return strncmp(left->label, right->label, sizeof(left->label)) == 0;
    }
};

class TagFileTable : public cHashSet<TagTableEntry *, const TagFileTag *, TagHashFunctions> {
public:
    TagFileTable() : cHashSet<TagTableEntry *, const TagFileTag *, TagHashFunctions>(0x65) {}
    ~TagFileTable();

    void Read(FILE *file);

protected:
    // Dromed.exe 0x00651590: the tag is the entry's first member.
    virtual tHashSetKey GetKey(tHashSetNode node) const { return (tHashSetKey)node; }
};

static ulong ReadLE32(const uchar *bytes)
{
    return (ulong)bytes[0] | ((ulong)bytes[1] << 8) | ((ulong)bytes[2] << 16) | ((ulong)bytes[3] << 24);
}

// Dromed.exe 0x00651610
TagFileTable::~TagFileTable()
{
    tHashSetHandle handle;
    TagTableEntry *entry;

    for (entry = GetFirst(handle); entry != NULL; entry = GetNext(handle))
        delete entry;
}

// Dromed.exe 0x00651680: count, then 20-byte entries (tag, offset, size).
void TagFileTable::Read(FILE *file)
{
    uchar raw[20];
    ulong count, i;

    memset(raw, 0, 4);
    fread(raw, 4, 1, file);
    count = ReadLE32(raw);
    for (i = 0; i < count; ++i) {
        TagTableEntry *entry = new TagTableEntry;

        memset(raw, 0, sizeof(raw));
        memset(raw + 12, 0xFF, 8);
        fread(raw, sizeof(raw), 1, file);
        memcpy(entry->tag.label, raw, sizeof(entry->tag.label));
        entry->offset = ReadLE32(raw + 12);
        entry->size = ReadLE32(raw + 16);
        Insert(entry);
    }
}

class cTagIter;

class TagFileBase : public ITagFile {
public:
    TagFileBase() : m_pFile(NULL), m_pCurrent(NULL), m_nPosition(0), m_nRefs(1) {}
    virtual ~TagFileBase();

    virtual long QueryInterface(const void *iid, void **object);
    virtual ulong AddRef() { return ++m_nRefs; }
    virtual ulong Release();
    virtual const TagVersion *GetVersion() { return &kTagFileVersion; }
    virtual const TagFileTag *CurrentBlock() { return m_pCurrent ? &m_pCurrent->tag : NULL; }
    virtual ulong BlockSize(const TagFileTag *tag);
    virtual ITagFileIter *Iterate();
    virtual long Seek(ulong offset, TagFileSeekMode mode);
    virtual ulong Tell() { return m_pCurrent ? m_nPosition : 0; }
    virtual ulong TellFromEnd() { return m_pCurrent ? m_pCurrent->size - m_nPosition : 0; }

    int IsOpen() const { return m_pFile != NULL; }

protected:
    void SetCurBlock(const TagFileTag *tag);
    int PrepSeek(ulong &offset, TagFileSeekMode mode);

    TagFileTable m_Table;
    FILE *m_pFile;
    TagTableEntry *m_pCurrent;
    ulong m_nPosition;
    ulong m_nRefs;

    friend class cTagIter;
};

class TagFileRead : public TagFileBase {
public:
    TagFileRead(const char *name);

    virtual TagFileOpenMode OpenMode() { return kTagOpenRead; }
    virtual long OpenBlock(const TagFileTag *tag, TagVersion *version);
    virtual long CloseBlock();
    virtual long Read(char *buffer, int length);
    // Dromed.exe 0x00652220
    virtual long Write(const char *buffer, int length) { return -1; }
    // Dromed.exe 0x00652230
    virtual long Move(char *buffer, int length) { return Read(buffer, length); }
};

// The iterator over all blocks (cTagIter, 0x1C bytes).
class cTagIter : public ITagFileIter {
public:
    cTagIter(TagFileTable *table) : m_pTable(table), m_pCurrent(NULL), m_nRefs(1)
    {
        m_Handle.index = (uint)-1;
        m_Handle.chunk = NULL;
        m_Handle.previous = NULL;
    }

    virtual long QueryInterface(const void *iid, void **object);
    // Dromed.exe 0x00651AF0
    virtual ulong AddRef() { return ++m_nRefs; }
    virtual ulong Release();
    virtual long Start();
    virtual int Done() { return m_pCurrent == NULL; }
    virtual long Next();
    virtual const TagFileTag *Tag() { return m_pCurrent ? &m_pCurrent->tag : NULL; }

private:
    tHashSetHandle m_Handle;
    TagFileTable *m_pTable;
    TagTableEntry *m_pCurrent;
    ulong m_nRefs;
};

// Dromed.exe 0x00651720: ITagFile and IUnknown (no GUIDs in the port: any
// request is answered with the file itself).
long TagFileBase::QueryInterface(const void *iid, void **object)
{
    *object = this;
    AddRef();
    return 0;
}

// Dromed.exe 0x00651790
ulong TagFileBase::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x006517C0
TagFileBase::~TagFileBase()
{
    if (m_pCurrent != NULL)
        CriticalMsg1("Tag file closing with a block still open");
    if (m_pFile != NULL)
        fclose(m_pFile);
    m_pFile = NULL;
}

// Dromed.exe 0x00651840
ulong TagFileBase::BlockSize(const TagFileTag *tag)
{
    TagTableEntry *entry = m_Table.Search(tag);

    return entry != NULL ? entry->size : (ulong)-1;
}

// Dromed.exe 0x006518C0
void TagFileBase::SetCurBlock(const TagFileTag *tag)
{
    m_pCurrent = tag != NULL ? m_Table.Search(tag) : NULL;
}

// Dromed.exe 0x00651940: turns offset into a file position; 0 when it lies
// in the block, < 0 before it, > 0 how far past its end.
int TagFileBase::PrepSeek(ulong &offset, TagFileSeekMode mode)
{
    ulong start, end;

    if (m_pCurrent == NULL)
        return 0;
    start = m_pCurrent->offset + 24;
    end = start + m_pCurrent->size;
    if (mode == kTagSeekFromStart)
        offset += start;
    else if (mode == kTagSeekFromHere)
        offset += ftell(m_pFile);
    else if (mode == kTagSeekFromEnd)
        offset += end;
    if (offset < start)
        return -24;
    if (offset <= end)
        return 0;
    return (int)(offset - m_pCurrent->offset - m_pCurrent->size - 24);
}

// Dromed.exe 0x006519D0: past the end only when writing (the block grows).
long TagFileBase::Seek(ulong offset, TagFileSeekMode mode)
{
    int past;

    if (m_pCurrent == NULL || (past = PrepSeek(offset, mode)) < 0)
        return TAGFILE_E_FAIL;
    if (past > 0 && OpenMode() == kTagOpenRead)
        return TAGFILE_E_FAIL;
    fseek(m_pFile, (long)offset, SEEK_SET);
    m_nPosition = offset - m_pCurrent->offset - 24;
    if (OpenMode() == kTagOpenWrite && m_nPosition > m_pCurrent->size)
        m_pCurrent->size = m_nPosition;
    return 0;
}

// Dromed.exe 0x00651B30
ITagFileIter *TagFileBase::Iterate()
{
    return new cTagIter(&m_Table);
}

// Dromed.exe 0x00651A90
long cTagIter::QueryInterface(const void *iid, void **object)
{
    *object = this;
    AddRef();
    return 0;
}

// Dromed.exe 0x00651B00
ulong cTagIter::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x00651B70
long cTagIter::Start()
{
    m_pCurrent = m_pTable->GetFirst(m_Handle);
    return 0;
}

// Dromed.exe 0x00651BA0
long cTagIter::Next()
{
    m_pCurrent = m_pTable->GetNext(m_Handle);
    return 0;
}

// Dromed.exe 0x00651F70
TagFileRead::TagFileRead(const char *name)
{
    uchar header[0x110];

    m_pFile = fopen(name, "rb");
    if (m_pFile == NULL)
        return;
    memset(header, 0, sizeof(header));
    fread(header, sizeof(header), 1, m_pFile);
    VersionNum version;

    version.major = (int)ReadLE32(header + 4);
    version.minor = (int)ReadLE32(header + 8);
    if (memcmp(header + 0x10C, "\xDE\xAD\xBE\xEF", 4) != 0 || VersionNumsCompare(&kTagFileVersion, &version) < 0) {
        fclose(m_pFile);
        m_pFile = NULL;
        return;
    }
    fseek(m_pFile, (long)ReadLE32(header), SEEK_SET);
    m_Table.Read(m_pFile);
}

// Dromed.exe 0x006520C0
long TagFileRead::OpenBlock(const TagFileTag *tag, TagVersion *version)
{
    uchar header[24];
    VersionNum found;

    if (m_pFile == NULL)
        return TAGFILE_E_FAIL;
    SetCurBlock(tag);
    if (m_pCurrent == NULL)
        return TAGFILE_E_FAIL;
    fseek(m_pFile, (long)m_pCurrent->offset, SEEK_SET);
    memset(header, 0, sizeof(header));
    if (fread(header, 1, sizeof(header), m_pFile) != sizeof(header)) {
        SetCurBlock(NULL);
        return TAGFILE_E_FAIL;
    }
    found.major = (int)ReadLE32(header + 12);
    found.minor = (int)ReadLE32(header + 16);
    if (VersionNumsCompare(version, &found) < 0) {
        SetCurBlock(NULL);
        return TAGFILE_E_FAIL;
    }
    *version = found;
    m_nPosition = 0;
    return 0;
}

// Dromed.exe 0x006521A0
long TagFileRead::CloseBlock()
{
    if (m_pCurrent == NULL)
        return TAGFILE_E_FAIL;
    SetCurBlock(NULL);
    return 0;
}

// Dromed.exe 0x006521C0: at most what is left of the block.
long TagFileRead::Read(char *buffer, int length)
{
    ulong left;
    size_t got;

    if (m_pFile == NULL || m_pCurrent == NULL)
        return -1;
    left = m_pCurrent->size - m_nPosition;
    if ((ulong)length > left)
        length = (int)left;
    got = fread(buffer, 1, (size_t)length, m_pFile);
    m_nPosition += got;
    return (long)got;
}

// Dromed.exe 0x00652250 (TagFileBase::Open)
ITagFile *TagFileOpen(const char *name, TagFileOpenMode mode)
{
    TagFileBase *file;

    if (mode != kTagOpenRead) {
        ThiefLogAlways("tagfile: %s: writing tag files is not reconstructed", name);
        return NULL;
    }
    file = new TagFileRead(name);
    if (!file->IsOpen()) {
        delete file;
        return NULL;
    }
    return file;
}

long TagFileReadLE32(ITagFile *file)
{
    uchar raw[4] = { 0, 0, 0, 0 };

    file->Read((char *)raw, 4);
    return (long)ReadLE32(raw);
}

short TagFileReadLE16(ITagFile *file)
{
    uchar raw[2] = { 0, 0 };

    file->Read((char *)raw, 2);
    return (short)(raw[0] | (raw[1] << 8));
}

float TagFileReadFloat(ITagFile *file)
{
    union {
        ulong bits;
        float value;
    } value;

    value.bits = (ulong)TagFileReadLE32(file);
    return value.value;
}
