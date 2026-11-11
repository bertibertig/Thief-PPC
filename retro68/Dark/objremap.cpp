// Thief PPC: src\object\objremap.cpp. The "OBJ_MAP" block (version 0.2)
// is a list of { s32 id, u32 size, char name[size] }, little-endian;
// older versions have no size and 16-byte names.

#include "objremap.h"
#include "appagg.h"
#include "hashpp.h"
#include "iobjsys.h"
#include "tagfile.h"
#include "traitman.h"

static const char kFile[] = "r:\\prj\\campatch\\skup\\campatch\\src\\objremap.cpp";

static const TagFileTag ObjMapTag = { "OBJ_MAP" };
static const TagVersion ObjMapVer = { 0, 2 };

typedef cHashTable<ObjID, ObjID> cObjMap;
static cObjMap *pObjMap; // Dromed.exe 0x007BA4A4

static void WriteLE32(ITagFile *file, ulong value)
{
    uchar bytes[4];

    bytes[0] = (uchar)value;
    bytes[1] = (uchar)(value >> 8);
    bytes[2] = (uchar)(value >> 16);
    bytes[3] = (uchar)(value >> 24);
    file->Write((const char *)bytes, 4);
}

// Dromed.exe 0x00428950
void SaveObjMappingTable(ITagFile *file)
{
    TagVersion version = ObjMapVer;
    IObjectSystem *objSys;
    IObjectQuery *query;
    const char *name;
    ObjID obj;

    if (file->OpenBlock(&ObjMapTag, &version) < 0)
        return;
    objSys = AppGetObj(IObjectSystem);
    for (query = objSys->Iter(kObjectAbstract); !query->Done(); query->Next()) {
        obj = query->Object();
        name = objSys->GetName(obj);
        if (name != NULL) {
            ulong size = (ulong)strlen(name) + 1;

            WriteLE32(file, (ulong)obj);
            WriteLE32(file, size);
            file->Write(name, (int)size);
        }
    }
    query->Release();
    file->CloseBlock();
    SafeRelease(objSys);
}

// Dromed.exe 0x00428A30: a short read is CriticalMsg'd and the entry used
// anyway, as in the original.
void LoadObjMappingTable(ITagFile *file)
{
    TagVersion version = ObjMapVer;
    ITraitManager *traitMan;
    IObjectSystem *objSys;
    ObjID loadObj, obj, missing;
    ulong size;
    uchar bytes[4];
    char *name;
    int fixedSize;

    delete pObjMap;
    pObjMap = new cObjMap;
    traitMan = AppGetObj(ITraitManager);
    objSys = AppGetObj(IObjectSystem);
    if (file->OpenBlock(&ObjMapTag, &version) >= 0) {
        fixedSize = !(version.major == ObjMapVer.major && version.minor == ObjMapVer.minor);
        while (file->TellFromEnd() > 0) {
            if (file->Read((char *)bytes, 4) != 4)
                CriticalMsg("len == sizeof(loadobj)", kFile, 0x69);
            loadObj = (ObjID)(bytes[0] | (bytes[1] << 8) | (bytes[2] << 16) | ((ulong)bytes[3] << 24));
            if (fixedSize) {
                size = 16;
            } else {
                if (file->Read((char *)bytes, 4) != 4)
                    CriticalMsg("len == sizeof(size)", kFile, 0x71);
                size = bytes[0] | (bytes[1] << 8) | (bytes[2] << 16) | ((ulong)bytes[3] << 24);
            }
            name = new char[size];
            if ((ulong)file->Read(name, (int)size) != size)
                CriticalMsg("len == size", kFile, 0x76);
            name[size - 1] = '\0';
            obj = objSys->GetObjectNamed(name);
            if (obj == OBJ_NULL) {
                traitMan->CreateBaseArchetype("Missing", &missing);
                obj = traitMan->CreateArchetype(name, missing);
            }
            if (obj != loadObj)
                pObjMap->Insert(loadObj, obj);
            delete[] name;
        }
        file->CloseBlock();
    }
    SafeRelease(objSys);
    SafeRelease(traitMan);
}

// Dromed.exe 0x00428D70
void ClearObjMappingTable()
{
    delete pObjMap;
    pObjMap = NULL;
}

// Dromed.exe 0x00428D90
void AddObjMappingToTable(ObjID target, ObjID source)
{
    if (pObjMap != NULL)
        pObjMap->Set(source, target);
}

// Dromed.exe 0x00429040
ObjID ObjRemapOnLoad(ObjID obj)
{
    ObjID result = obj;

    if (pObjMap != NULL)
        pObjMap->Lookup(obj, &result);
    return result;
}
