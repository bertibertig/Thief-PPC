// Thief PPC: src\object\linkstor.cpp: the L$ and LD$ blocks of a relation
// (re/formats/links.md), and the link map of a load.
//
// L$<relation>: per link its ID (u32), source (s32), destination (s32) and
// flavor (s16). LD$<relation>: the data ops' version (u32), then per link
// its ID (u32) and the data as the ops write it. Both blocks are version
// 2.<relation version>; links of version 1 carried a 14-bit index only.

#include "linkstor.h"

#include "appagg.h"
#include "dataops_.h"
#include "hashpp.h"
#include "iobjsys.h"
#include "linkman.h"
#include "lnkquery.h"
#include "objremap.h"
#include "relation.h"
#include "tagfile.h"
#include "thief_platform.h"

DEFINE_LG_GUID(IID_ILinkStore, 0x316);
DEFINE_LG_GUID(IID_ILinkDataStore, 0x317);

enum {
    kLinkVerRelationVersioning = 1,
    kLinkVerIDFormat = 2  // L$ and LD$ major version
};

// The index of a version 1 link ID: 14 bits, signed.
#define OLD_LINK_IDX(id) ((short)((short)((id) << 2) / 4))

// Dromed.exe 0x007DCC50
static IObjectSystem *gpObjSys;

static IObjectSystem *ObjSys()
{
    if (gpObjSys == NULL)
        gpObjSys = AppGetObj(IObjectSystem);
    return gpObjSys;
}

// Dromed.exe 0x004ECD00: a link goes into the file of partition if both
// ends do, or one does and the other is in a lower partition. partition
// is the whole database message, so the comparison holds for every
// non-concrete partition (as in 1.37).
static int IsLinkSavePartition(LinkID, ObjID source, ObjID dest, int partition)
{
    int in = 0;
    ulong destPart;

    if (ObjSys()->IsObjSavePartition(source, partition))
        in = 1;
    if (ObjSys()->IsObjSavePartition(dest, partition))
        ++in;
    if (in == 0)
        return FALSE;
    if (in == 2)
        return TRUE;
    destPart = ObjSys()->ObjDefaultPartition(dest) & ~1u;
    if (destPart == 0)
        return FALSE;
    return destPart < (ulong)partition;
}

// Dromed.exe 0x004ECDB0: opens prefix + the relation's name (11 characters
// at most) with version->major given and the relation's version as the
// minor. *version is the file's version after. Blocks older than the
// relation's oldest version are closed again.
static int OpenLinkBlock(IRelation *rel, ITagFile *file, const char *prefix, TagVersion *version)
{
    const sRelationDesc *desc = rel->Describe();
    TagVersion wanted;
    TagFileTag tag;
    ulong minor, oldest;

    version->minor = desc->version;
    wanted = *version;
    memset(&tag, 0, sizeof(tag));
    strcpy(tag.label, prefix);
    strncat(tag.label, desc->name, sizeof(tag.label) - 1 - strlen(prefix));
    if (file->OpenBlock(&tag, version) != TAGFILE_OK)
        return FALSE;
    if (version->major != wanted.major || version->minor != wanted.minor) {
        minor = version->major < kLinkVerRelationVersioning ? 0 : version->minor;
        oldest = desc->oldest != 0 ? desc->oldest : (ulong)wanted.minor;
        if (minor < oldest) {
            file->CloseBlock();
            return FALSE;
        }
    }
    return TRUE;
}

static void WriteLinkRecord(ITagFile *file, LinkID id, const sLink *link)
{
    uchar buffer[10];

    ThiefWriteLE32(buffer, (ulong)id);
    file->Write((const char *)buffer, 4);
    ThiefWriteLE32(buffer, (ulong)link->source);
    ThiefWriteLE32(buffer + 4, (ulong)link->dest);
    buffer[8] = (uchar)link->flavor;
    buffer[9] = (uchar)((ushort)link->flavor >> 8);
    file->Write((const char *)buffer, 10);
}

static void ReadLinkRecord(ITagFile *file, LinkID *id, sLink *link)
{
    uchar buffer[10];

    file->Read((char *)buffer, 4);
    *id = (LinkID)ThiefReadLE32(buffer);
    file->Read((char *)buffer, 10);
    link->source = (ObjID)ThiefReadLE32(buffer);
    link->dest = (ObjID)ThiefReadLE32(buffer + 4);
    link->flavor = (RelationID)(buffer[8] | (buffer[9] << 8));
}

// Dromed.exe 0x004ECB20
HRESULT cBaseLinkStore::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_ILinkStore) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x004ECB80
HRESULT cBaseLinkStore::Save(RelationID id, ITagFile *file, int partition)
{
    IRelation *rel = g_pLinkMan->GetRelation(id);
    TagVersion version = { kLinkVerIDFormat, 0 };
    HRESULT result = S_OK;
    ILinkQuery *query;
    LinkID link;
    sLink data;

    if (OpenLinkBlock(rel, file, "L$", &version)) {
        query = GetAll(id);
        for (; !query->Done(); query->Next()) {
            link = query->ID();
            query->Link(&data);
            if (IsLinkSavePartition(link, data.source, data.dest, partition) && ObjSys()->Exists(data.source)
                && ObjSys()->Exists(data.dest))
                WriteLinkRecord(file, link, &data);
        }
        SafeRelease(query);
        file->CloseBlock();
    } else
        result = E_FAIL;
    SafeRelease(rel);
    return result;
}

// Dromed.exe 0x004ECEA0: links to objects that are gone or outside the
// partition are dropped; a link whose ID is taken gets a new one, noted
// in the link map for the data.
HRESULT cBaseLinkStore::Load(RelationID id, ITagFile *file, int partition)
{
    IRelation *rel = g_pLinkMan->GetRelation(id);
    TagVersion version = { kLinkVerIDFormat, 0 };
    HRESULT result = S_OK;
    LinkID link, newLink;
    sLink data, dummy;
    int part;

    if (OpenLinkBlock(rel, file, "L$", &version)) {
        while (file->TellFromEnd() != 0) {
            ReadLinkRecord(file, &link, &data);
            data.source = ObjRemapOnLoad(data.source);
            data.dest = ObjRemapOnLoad(data.dest);
            if (!ObjSys()->Exists(data.source) || !ObjSys()->Exists(data.dest))
                continue;
            if (!ObjSys()->IsObjLoadPartition(data.source, partition)
                && !ObjSys()->IsObjLoadPartition(data.dest, partition))
                continue;
            if (version.major < kLinkVerIDFormat) {
                part = data.source < 0 && data.dest < 0 ? kLinkGameSys : kLinkMission;
                link = LINKID_MAKE(id, part, OLD_LINK_IDX(link));
            } else
                link = LINKID_MAKE2(id, link);
            data.flavor = id;
            if (Get(link, &dummy)) {
                newLink = Add(&data);
                AddLinkMappingToTable(newLink, link);
            } else
                AddAtID(link, &data);
        }
        file->CloseBlock();
    } else
        result = E_FAIL;
    SafeRelease(rel);
    return result;
}

// Dromed.exe 0x004ED110
HRESULT cBaseLinkDataStore::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_ILinkDataStore) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x004DF240 (folded)
ULONG cBaseLinkDataStore::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// The relation's data ops, or fixed-size ops of its data size.
static IDataOps *RelationDataOps(IRelation *rel)
{
    const sRelationDataDesc *desc = rel->DescribeData();

    if (desc->data_ops != NULL) {
        desc->data_ops->AddRef();
        return desc->data_ops;
    }
    return new cFixedSizeDataOps(desc->size, desc->layout);
}

// Dromed.exe 0x004ED170
HRESULT cBaseLinkDataStore::Save(RelationID id, ITagFile *file, int partition)
{
    IRelation *rel = g_pLinkMan->GetRelation(id);
    TagVersion version = { kLinkVerIDFormat, 0 };
    HRESULT result = S_OK;
    ILinkQuery *query;
    IDataOps *ops;
    uchar buffer[4];
    LinkID link;
    sLink data;
    void *value;

    if (OpenLinkBlock(rel, file, "LD$", &version)) {
        ops = RelationDataOps(rel);
        ThiefWriteLE32(buffer, (ulong)ops->Version());
        file->Write((const char *)buffer, 4);
        cDataOpsTagFile dataFile(file);
        query = g_pLinkMan->Query(LINKOBJ_WILDCARD, LINKOBJ_WILDCARD, id);
        for (; !query->Done(); query->Next()) {
            link = query->ID();
            query->Link(&data);
            if (IsLinkSavePartition(link, data.source, data.dest, partition) && (value = Get(link)) != NULL) {
                ThiefWriteLE32(buffer, (ulong)link);
                file->Write((const char *)buffer, 4);
                ops->Write(sDatum(value), &dataFile);
            }
        }
        SafeRelease(query);
        SafeRelease(ops);
        file->CloseBlock();
    } else
        result = E_FAIL;
    SafeRelease(rel);
    return result;
}

// Dromed.exe 0x004ED370: data of links that did not load is dropped.
HRESULT cBaseLinkDataStore::Load(RelationID id, ITagFile *file, int)
{
    IRelation *rel = g_pLinkMan->GetRelation(id);
    TagVersion version = { kLinkVerIDFormat, 0 };
    HRESULT result = S_OK;
    IDataOps *ops;
    uchar buffer[4];
    int dataVersion, part;
    LinkID link, raw;
    sLink dummy;
    sDatum value;

    if (OpenLinkBlock(rel, file, "LD$", &version)) {
        ops = RelationDataOps(rel);
        file->Read((char *)buffer, 4);
        dataVersion = (int)ThiefReadLE32(buffer);
        cDataOpsTagFile dataFile(file);
        while (file->TellFromEnd() != 0) {
            file->Read((char *)buffer, 4);
            raw = (LinkID)ThiefReadLE32(buffer);
            value = ops->New();
            ops->Read(&value, &dataFile, dataVersion);
            if (version.major < kLinkVerIDFormat) {
                // The first partition that has the index but no data yet.
                for (part = 0; part < kNumLinkPartitions; ++part) {
                    link = LinkRemapOnLoad(LINKID_MAKE(id, part, OLD_LINK_IDX(raw)));
                    if (rel->Get(link, &dummy) && Get(link) == NULL)
                        break;
                }
            } else
                link = LinkRemapOnLoad(LINKID_MAKE2(id, raw));
            if (rel->Get(link, &dummy))
                Set(link, value.value);
            ops->Delete(value);
        }
        SafeRelease(ops);
        file->CloseBlock();
    } else
        result = E_FAIL;
    SafeRelease(rel);
    return result;
}

// Dromed.exe 0x004ED5F0
HRESULT cBaseLinkDataStore::Reset(RelationID id)
{
    ILinkQuery *query = g_pLinkMan->Query(LINKOBJ_WILDCARD, LINKOBJ_WILDCARD, id);

    for (; !query->Done(); query->Next())
        Remove(query->ID());
    SafeRelease(query);
    return S_OK;
}

// Dromed.exe 0x007DCC54 (cLinkMap): loaded ID -> the ID the link got.
static cHashTable<LinkID, LinkID, cHashTableFunctions<LinkID> > *gpLinkMap;

// Dromed.exe 0x004ED650
void ClearLinkMappingTable()
{
    delete gpLinkMap;
    gpLinkMap = NULL;
}

// Dromed.exe 0x004ED670
void AddLinkMappingToTable(LinkID target, LinkID source)
{
    if (gpLinkMap == NULL)
        gpLinkMap = new cHashTable<LinkID, LinkID, cHashTableFunctions<LinkID> >;
    gpLinkMap->Set(source, target);
}

// Dromed.exe 0x004ED8A0
LinkID LinkRemapOnLoad(LinkID id)
{
    LinkID result = id;

    if (gpLinkMap != NULL)
        gpLinkMap->Lookup(id, &result);
    return result;
}
