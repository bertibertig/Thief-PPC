// Thief PPC: src\object\propsave.cpp: a property's values in a tag file.
//
// Block "P$" + the first 9 characters of the name, version 2 with the
// property's version in the high and the data ops' version in the low
// word of the minor number. Each value is an object ID (s32), the size
// of the data (u32) and the data, written by the store's ops.

#include "propimp.h"

#include "appagg.h"
#include "dataops_.h"
#include "iobjsys.h"

enum { kPropBlockMajor = 2 };

// Dromed.exe 0x007E0CE4
static IObjectSystem *pObjSys;

static IObjectSystem *ObjSys()
{
    if (pObjSys == NULL)
        pObjSys = AppGetObj(IObjectSystem);
    return pObjSys;
}

// Dromed.exe 0x004F70F0: TRUE if the block is open. *version is the ops'
// version on the way in and the file's on the way out. A block older than
// the description's oldest version is closed again.
static int OpenPropBlock(const sPropertyDesc *desc, ITagFile *file, int *version)
{
    TagFileTag tag;
    TagVersion expected, found;
    ulong propVersion, oldest;
    int open;

    memset(&tag, 0, sizeof(tag));
    strcpy(tag.label, "P$");
    strncat(tag.label, desc->name, sizeof(tag.label) - 1 - strlen(tag.label));
    expected.major = kPropBlockMajor;
    expected.minor = (desc->version << 16) | *version;
    found = expected;
    open = file->OpenBlock(&tag, &found) == TAGFILE_OK;
    *version = found.minor & 0xFFFF;
    if (found.major == kPropBlockMajor && found.minor == expected.minor)
        return open;
    propVersion = found.major < kPropBlockMajor ? 0 : (ulong)found.minor >> 16;
    oldest = desc->oldest != 0 ? desc->oldest : desc->version;
    if (propVersion < oldest) {
        file->CloseBlock();
        return FALSE;
    }
    return open;
}

// Dromed.exe 0x004F6F40: the size is filled in after the data.
void cStoredProperty::write_obj(ObjID obj, IDataOpsFile *file, ulong)
{
    uchar header[8];
    ulong start = file->Tell(), dataStart, end;

    ThiefWriteLE32(header, obj);
    ThiefWriteLE32(header + 4, 0);
    file->Write(header, sizeof(header));
    dataStart = file->Tell();
    m_pStore->WriteObj(obj, file);
    end = file->Tell();
    file->Seek(kDataOpSeekFromStart, start);
    ThiefWriteLE32(header + 4, end - dataStart);
    file->Write(header, sizeof(header));
    file->Seek(kDataOpSeekFromStart, end);
}

// Dromed.exe 0x004F6FD0: the existing objects of the partition msg names.
void cStoredProperty::Save(ITagFile *file, ulong msg)
{
    cDataOpsTagFile dataFile(file);
    sPropertyObjIter iter;
    int version;
    ObjID obj;
    sDatum value;

    if (m_Desc.flags & kPropertyTransient)
        return;
    version = m_pStore->WriteVersion();
    OpenPropBlock(&m_Desc, file, &version);
    m_pStore->IterStart(&iter);
    while (m_pStore->IterNext(&iter, &obj, &value)) {
        if (ObjSys()->Exists(obj) && pObjSys->IsObjSavePartition(obj, msg))
            write_obj(obj, &dataFile, msg);
    }
    m_pStore->IterStop(&iter);
    file->CloseBlock();
}

// Dromed.exe 0x004F71D0: whatever happens, the next value starts after
// this one's data.
void cStoredProperty::read_obj(IDataOpsFile *file, ulong msg, int version)
{
    uchar header[8];
    ObjID obj;
    ulong end;

    file->Read(header, sizeof(header));
    obj = (ObjID)ThiefReadLE32(header);
    end = file->Tell() + ThiefReadLE32(header + 4);
    if (ObjSys()->IsObjLoadPartition(obj, msg)) {
        obj = pObjSys->RemapOnLoad(obj);
        if (pObjSys->Exists(obj))
            m_pStore->ReadObj(obj, file, version);
    }
    file->Seek(kDataOpSeekFromStart, end);
}

// Dromed.exe 0x004F72A0
void cStoredProperty::Load(ITagFile *file, ulong msg)
{
    cDataOpsTagFile dataFile(file);
    int version;

    if (m_Desc.flags & kPropertyTransient)
        return;
    version = m_pStore->WriteVersion();
    if (!OpenPropBlock(&m_Desc, file, &version))
        return;
    while (file->TellFromEnd() > 0)
        read_obj(&dataFile, msg, version);
    file->CloseBlock();
}
