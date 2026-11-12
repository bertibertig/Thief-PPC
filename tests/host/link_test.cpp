// Thief PPC host test: the link system (Dark/linkman.cpp, relation.cpp,
// linkarry.cpp, linkstor.cpp, the query databases and queries) against
// the behaviour read from Dromed.exe 1.37, with the real object system,
// property manager and link manager and a fake trait manager in the
// aggregate: relation IDs, names and the inverse, links and their data,
// the queries of every case (one relation and all of them), listener
// messages, locks that defer deaths, removal with a deleted object, a
// save and load, and the L$/LD$ blocks of every relation of dark.gam and
// miss1.mis.
//
//   tools/host_run.sh --build-only
//   O=.host-out/obj
//   g++ -m32 -g -std=gnu++98 -iquote retro68/Dark -iquote retro68/Tech/comtools \
//       -iquote retro68/Tech/cpptools -iquote retro68/Tech/lg -iquote retro68/Tech/appcore \
//       -iquote retro68/Tech/config -iquote retro68/Tech/tagfile -iquote retro68/Platform \
//       -idirafter retro68/Platform/win32-include tests/host/link_test.cpp \
//       $O/Dark_objsys.cpp.o $O/Dark_objquery.cpp.o $O/Dark_objremap.cpp.o \
//       $O/Dark_propguid.cpp.o $O/Dark_traitiid.cpp.o \
//       $O/Dark_dataops.cpp.o $O/Dark_nameprop.cpp.o $O/Dark_property.cpp.o \
//       $O/Dark_propface.cpp.o $O/Dark_propman.cpp.o $O/Dark_propmix.cpp.o \
//       $O/Dark_propnull.cpp.o $O/Dark_propsave.cpp.o $O/Dark_propstor.cpp.o \
//       $O/Dark_strprop.cpp.o $O/Dark_link*.o $O/Dark_lnk*.o $O/Dark_querynul.cpp.o \
//       $O/Dark_rel*.o $O/Tech_comtools_*.o $O/Tech_cpptools_*.o \
//       $O/Tech_lg_appagg.cpp.o $O/Tech_lg_hashfns.cpp.o $O/Tech_lg_lglog.cpp.o \
//       $O/Tech_appcore_appcore.cpp.o $O/Tech_config_*.o $O/Tech_tagfile_*.o \
//       $O/Tech_dstruct_hash.c.o $O/Platform_msvc_qsort.c.o $O/Platform_win32_file.c.o \
//       $O/Platform_thief_trace.c.o $O/Platform_win32_ini.c.o $O/Platform_win32_mapping.c.o \
//       -o link_test
//   THIEF_ROOT="$THIEF_INSTALL_DIR" ./link_test

#include <map>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "aggmemb.h"
#include "appagg.h"
#include "appcore.h"
#include "config.h"
#include "dataops_.h"
#include "iobjsys.h"
#include "link.h"
#include "linkman.h"
#include "lnkquery.h"
#include "netprops.h"
#include "objremap.h"
#include "osysbase.h"
#include "playrobj.h"
#include "propface.h"
#include "propman.h"
#include "relation.h"
#include "tagfile.h"
#include "thief_platform.h"
#include "traitman.h"
#include "app_stubs.h"

HRESULT PropertyManagerCreate();

extern "C" void ThiefLog(const char *, ...) {}
extern "C" void ThiefLogAlways(const char *, ...) {}

static int s_nFailures;
static int s_nCritical;
static std::string s_Log;

extern "C" void CriticalMsg(const char *text, const char *, int)
{
    ++s_nCritical;
    printf("  CriticalMsg: %s\n", text);
}

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
            ++s_nFailures;                                                   \
        }                                                                    \
    } while (0)

static void Log(const char *format, ...)
{
    char buffer[256];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    s_Log += buffer;
    s_Log += ' ';
}

static int Expect(const char *expected)
{
    int ok = s_Log == expected;

    if (!ok)
        printf("  log:      %s\n  expected: %s\n", s_Log.c_str(), expected);
    s_Log.clear();
    return ok;
}

// Stand-ins of the modules that are not part of this test.
ObjID gPlayerObj;
int ObjNetworkCategory(ObjID)
{
    return kObjNetworkNone;
}

static IUnknown *s_pOuter;

static std::map<ObjID, ObjID> s_Archetypes;

// A trait over the archetype chain only (no metaproperties).
class cFakeTrait : public ITrait {
public:
    cFakeTrait(const sTraitDesc *desc, const sTraitPredicate *pred) : m_nRefs(1), m_Desc(*desc), m_Pred(*pred) {}
    virtual ~cFakeTrait() {}
    virtual HRESULT QueryInterface(REFIID, void **ppObject)
    {
        *ppObject = NULL;
        return E_NOINTERFACE;
    }
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release()
    {
        if (--m_nRefs != 0)
            return m_nRefs;
        delete this;
        return 0;
    }
    virtual const sTraitDesc *Describe() { return &m_Desc; }
    virtual int PossessedBy(ObjID obj) { return IntrinsicTo(obj) || GetDonor(obj) != OBJ_NULL; }
    virtual int IntrinsicTo(ObjID obj) { return m_Pred.func(obj, m_Pred.data); }
    virtual HRESULT Touch(ObjID) { return S_OK; }
    virtual ObjID GetDonor(ObjID obj)
    {
        if (m_Desc.flags & kTraitUninherited)
            return OBJ_NULL;
        for (;;) {
            obj = s_Archetypes.count(obj) ? s_Archetypes[obj] : OBJ_NULL;
            if (obj == OBJ_NULL || IntrinsicTo(obj))
                return obj;
        }
    }
    virtual IObjectQuery *GetAllDonors(ObjID) { return NULL; }
    virtual IObjectQuery *GetAllHeirs(ObjID, eObjConcreteness) { return NULL; }

private:
    ulong m_nRefs;
    sTraitDesc m_Desc;
    sTraitPredicate m_Pred;
};

class cFakeTraitMan : public ITraitManager {
public:
    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return s_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return s_pOuter->AddRef(); }
    virtual ULONG Release() { return s_pOuter->Release(); }
    virtual HRESULT CreateBaseArchetype(const char *, ObjID *archetype)
    {
        *archetype = ROOT_ARCHETYPE;
        return S_OK;
    }
    virtual ObjID CreateArchetype(const char *, ObjID) { return OBJ_NULL; }
    virtual ObjID CreateConcreteArchetype(const char *, ObjID) { return OBJ_NULL; }
    virtual ObjID GetArchetype(ObjID obj) { return s_Archetypes.count(obj) ? s_Archetypes[obj] : OBJ_NULL; }
    virtual HRESULT SetArchetype(ObjID, ObjID) { return S_OK; }
    virtual int IsArchetype(ObjID obj) { return obj < 0; }
    virtual ObjID RootMetaProperty() { return OBJ_NULL; }
    virtual ObjID CreateMetaProperty(const char *, ObjID) { return OBJ_NULL; }
    virtual int IsMetaProperty(ObjID) { return FALSE; }
    virtual HRESULT AddObjMetaProperty(ObjID, ObjID) { return S_OK; }
    virtual HRESULT AddObjMetaPropertyPrioritized(ObjID, ObjID, tMetaPropertyPriority) { return S_OK; }
    virtual HRESULT RemoveObjMetaProperty(ObjID, ObjID) { return S_OK; }
    virtual HRESULT RemoveObjMetaPropertyPrioritized(ObjID, ObjID, tMetaPropertyPriority) { return S_OK; }
    virtual int ObjHasDonor(ObjID, ObjID) { return FALSE; }
    virtual int ObjHasDonorIntrinsically(ObjID, ObjID) { return FALSE; }
    virtual int ObjIsDonor(ObjID obj) { return obj < 0; }
    virtual IObjectQuery *Query(ObjID, eTraitQueryType) { return NULL; }
    virtual ITrait *CreateTrait(const sTraitDesc *desc, const sTraitPredicate *pred)
    {
        return new cFakeTrait(desc, pred);
    }
    virtual HRESULT Listen(HierarchyListenFunc, HierarchyListenerData) { return S_OK; }
    virtual HRESULT AddObject(ObjID obj, ObjID archetype)
    {
        s_Archetypes[obj] = archetype;
        return S_OK;
    }
    virtual HRESULT RemoveObject(ObjID obj)
    {
        s_Archetypes.erase(obj);
        return S_OK;
    }
    virtual HRESULT Notify(eObjNotifyMsg msg, ObjNotifyData)
    {
        if (NOTIFY_MSG(msg) == kObjNotifyReset)
            s_Archetypes.clear();
        return S_OK;
    }
};

static cFakeTraitMan s_TraitMan;

// A tag file in memory, one byte vector per block.
class cMemTagFile : public ITagFile {
public:
    cMemTagFile() : m_bWriting(TRUE), m_pBlock(NULL), m_nPos(0) {}

    virtual long QueryInterface(const void *, void **) { return E_NOINTERFACE; }
    virtual ulong AddRef() { return 1; }
    virtual ulong Release() { return 1; }
    virtual const TagVersion *GetVersion() { return NULL; }
    virtual TagFileOpenMode OpenMode() { return m_bWriting ? kTagOpenWrite : kTagOpenRead; }
    virtual long OpenBlock(const TagFileTag *tag, TagVersion *version)
    {
        if (m_bWriting) {
            m_pBlock = &m_Blocks[tag->label];
            m_pBlock->clear();
            m_Versions[tag->label] = *version;
        } else {
            if (m_Blocks.count(tag->label) == 0)
                return E_FAIL;
            m_pBlock = &m_Blocks[tag->label];
            *version = m_Versions[tag->label];
        }
        m_nPos = 0;
        return S_OK;
    }
    virtual long CloseBlock()
    {
        m_pBlock = NULL;
        return S_OK;
    }
    virtual const TagFileTag *CurrentBlock() { return NULL; }
    virtual ulong BlockSize(const TagFileTag *) { return 0; }
    virtual ITagFileIter *Iterate() { return NULL; }
    virtual long Seek(ulong offset, TagFileSeekMode mode)
    {
        if (mode != kTagSeekFromStart)
            return E_FAIL;
        m_nPos = offset;
        return S_OK;
    }
    virtual ulong Tell() { return m_nPos; }
    virtual ulong TellFromEnd() { return m_pBlock->size() - m_nPos; }
    virtual long Read(char *buffer, int length)
    {
        if ((ulong)length > TellFromEnd())
            length = TellFromEnd();
        if (length > 0)
            memcpy(buffer, &(*m_pBlock)[m_nPos], length);
        m_nPos += length;
        return length;
    }
    virtual long Write(const char *buffer, int length)
    {
        if (m_pBlock->size() < m_nPos + length)
            m_pBlock->resize(m_nPos + length);
        if (length > 0)
            memcpy(&(*m_pBlock)[m_nPos], buffer, length);
        m_nPos += length;
        return length;
    }
    virtual long Move(char *buffer, int length) { return m_bWriting ? Write(buffer, length) : Read(buffer, length); }

    int m_bWriting;
    std::map<std::string, std::vector<uchar> > m_Blocks;
    std::map<std::string, TagVersion> m_Versions;

private:
    std::vector<uchar> *m_pBlock;
    ulong m_nPos;
};

static void AddFake(IUnknown *outer, const GUID *id, const char *name, IUnknown *fake)
{
    sAggAddInfo info;

    info.pID = id;
    info.pszName = name;
    info.pAggregated = fake;
    info.pControl = NULL;
    info.controlPriority = 0;
    info.pControlConstraints = NULL;
    AddToAggregate(outer, &info, 1);
}

static std::string Fmt(const char *format, ...)
{
    char buffer[256];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    return buffer;
}

static sRelationDesc RelDesc(const char *name, ulong flags = 0, ulong version = 0)
{
    sRelationDesc desc;

    memset(&desc, 0, sizeof(desc));
    strcpy(desc.name, name);
    desc.flags = flags;
    desc.version = version;
    return desc;
}

static sRelationDataDesc DataDesc(ulong size, ulong flags = 0)
{
    sRelationDataDesc desc;

    memset(&desc, 0, sizeof(desc));
    strcpy(desc.type, size != 0 ? "int" : "None");
    desc.size = size;
    desc.flags = flags;
    return desc;
}

static void RelListener(sRelationListenMsg *msg, void *data)
{
    Log("%s%x:%d>%d", (const char *)data, msg->type, msg->link.source, msg->link.dest);
}

// The IDs of a query, then it is released.
static std::vector<LinkID> IDs(ILinkQuery *query)
{
    std::vector<LinkID> ids;

    for (; !query->Done(); query->Next())
        ids.push_back(query->ID());
    query->Release();
    return ids;
}

static void TestRelations(ILinkManager *linkMan)
{
    sRelationDesc ad = RelDesc("TestRel"), bd = RelDesc("TestSym", kRelationDirectionless);
    sRelationDataDesc dd = DataDesc(0);
    IRelation *a = CreateStandardRelation(&ad, &dd, kQCaseSetAll);
    IRelation *b = CreateStandardRelation(&bd, &dd, kQCaseSetSourceKnown);
    IRelation *rel, *inv;
    sRelationIter iter;
    RelationID id;
    int count = 0, seen = 0;

    CHECK(a->GetID() > 0 && b->GetID() == a->GetID() + 1);
    rel = linkMan->GetRelationNamed("testrel");
    CHECK(rel == a);
    rel->Release();
    rel = linkMan->GetRelationNamed("~TestRel");
    CHECK(rel->GetID() == -a->GetID() && strcmp(rel->Describe()->name, "~TestRel") == 0);
    inv = rel->Inverse();
    CHECK(inv == a);
    inv->Release();
    rel->Release();
    rel = linkMan->GetRelation(-a->GetID());
    CHECK(rel->GetID() == -a->GetID());
    rel->Release();
    // A directionless relation is its own inverse.
    rel = b->Inverse();
    CHECK(rel == b);
    rel->Release();
    rel = linkMan->GetRelationNamed("NoSuchRel");
    CHECK(rel->GetID() == RELID_NULL && strcmp(rel->Describe()->name, "NULL") == 0);
    CHECK(strcmp(rel->DescribeData()->type, "None") == 0 && IDs(rel->Query(1, 2)).empty());
    rel->Release();
    rel = linkMan->GetRelation(0x7FF);
    CHECK(rel->GetID() == RELID_NULL);
    rel->Release();

    linkMan->IterStart(&iter);
    while (linkMan->IterNext(&iter, &id)) {
        ++count;
        if (id == a->GetID() || id == b->GetID())
            ++seen;
    }
    linkMan->IterStop(&iter);
    CHECK(seen == 2 && count >= 2);

    // Removed, the slot holds the null relation and the name is free.
    id = b->GetID();
    CHECK(linkMan->RemoveRelation(id) == S_OK);
    CHECK(linkMan->RemoveRelation(id) == E_FAIL);
    rel = linkMan->GetRelation(id);
    CHECK(rel->GetID() == RELID_NULL);
    rel->Release();
    rel = linkMan->GetRelationNamed("TestSym");
    CHECK(rel->GetID() == RELID_NULL);
    rel->Release();
    b->Release();
    a->Release();
}

static void TestLinks(IObjectSystem *objSys, ILinkManager *linkMan)
{
    sRelationDesc rd = RelDesc("TestLinks"), od = RelDesc("TestOther");
    sRelationDataDesc dd = DataDesc(4), auto_dd = DataDesc(4, kRelationDataAutoCreate);
    IRelation *rel = CreateStandardRelation(&rd, &dd, kQCaseSetAll);
    IRelation *other = CreateStandardRelation(&od, &auto_dd, kQCaseSetSourceKnown | kQCaseSetDestKnown);
    IRelation *inv;
    RelationID id = rel->GetID(), oid = other->GetID();
    ObjID x = objSys->Create(ROOT_ARCHETYPE, kObjectAbstract), y = objSys->Create(ROOT_ARCHETYPE, kObjectAbstract);
    ObjID a = objSys->Create(ROOT_ARCHETYPE, kObjectConcrete), b = objSys->Create(ROOT_ARCHETYPE, kObjectConcrete);
    ObjID c = objSys->Create(ROOT_ARCHETYPE, kObjectConcrete);
    LinkID l1, l2, l3, l4, lx, lo;
    int value = 7, *data;
    std::vector<LinkID> ids;
    ILinkQuery *query;
    sLink link;
    int lock;

    CHECK(rel->Listen(kListenLinkBirth | kListenLinkDeath | kListenLinkModify | kListenLinkPostMortem, RelListener,
                      (void *)"r") == S_OK);
    l1 = rel->AddFull(a, b, &value);
    l2 = rel->Add(a, c);
    l3 = linkMan->Add(b, c, id);
    lx = rel->Add(x, y);
    // With data the birth is a modification too.
    CHECK(Expect(Fmt("r3:%d>%d r2:%d>%d r2:%d>%d r2:%d>%d ", a, b, a, c, b, c, x, y).c_str()));
    // Concrete links in partition 1, links between abstract objects in 0.
    CHECK(l1 == LINKID_MAKE(id, kLinkMission, 0) && l2 == LINKID_MAKE(id, kLinkMission, 1));
    CHECK(l3 == LINKID_MAKE(id, kLinkMission, 2) && lx == LINKID_MAKE(id, kLinkGameSys, 0));
    CHECK(linkMan->Get(l1, &link) && link.source == a && link.dest == b && link.flavor == id);
    CHECK((data = (int *)linkMan->GetData(l1)) != NULL && *data == 7);
    CHECK(rel->GetData(l2) == NULL);
    value = 9;
    CHECK(rel->SetData(l2, &value) == S_OK && *(int *)rel->GetData(l2) == 9);
    CHECK(Expect(Fmt("r1:%d>%d ", a, c).c_str()));

    // One relation, every query case.
    ids = IDs(rel->Query(a, LINKOBJ_WILDCARD));
    CHECK(ids.size() == 2 && ids[0] == l1 && ids[1] == l2);
    ids = IDs(rel->Query(LINKOBJ_WILDCARD, c));
    CHECK(ids.size() == 2);
    ids = IDs(rel->Query(a, b));
    CHECK(ids.size() == 1 && ids[0] == l1);
    CHECK(IDs(rel->Query(b, a)).empty());
    CHECK(rel->GetSingleLink(a, b) == l1 && rel->AnyLinks(b, c) && !rel->AnyLinks(c, LINKOBJ_WILDCARD));

    // The inverse sees the links from their destination.
    inv = rel->Inverse();
    query = inv->Query(c, LINKOBJ_WILDCARD);
    CHECK(!query->Done() && query->Link(&link) == S_OK && link.source == c && link.flavor == -id);
    CHECK(LINKID_RELATION(query->ID()) == -id);
    query->Release();
    ids = IDs(inv->Query(c, LINKOBJ_WILDCARD));
    CHECK(ids.size() == 2 && (ids[0] == LINKID_INVERT(l2) || ids[0] == LINKID_INVERT(l3)));
    CHECK(inv->Get(LINKID_INVERT(l1), &link) && link.source == b && link.dest == a);
    query = rel->Query(a, b);
    ILinkQuery *iq = query->Inverse();
    CHECK(!iq->Done() && iq->ID() == LINKID_INVERT(l1) && *(int *)iq->Data() == 7);
    iq->Release();
    query->Release();
    inv->Release();

    // Over every relation.
    lo = other->Add(a, b);
    CHECK(*(int *)other->GetData(lo) == 0); // made on demand
    ids = IDs(linkMan->Query(a, LINKOBJ_WILDCARD, RELID_WILDCARD));
    CHECK(ids.size() == 3);
    // Known destination: the links to b, and the links from b turned
    // around.
    ids = IDs(linkMan->Query(LINKOBJ_WILDCARD, b, RELID_WILDCARD));
    CHECK(ids.size() == 3);
    ids = IDs(LinkQuery(a, b, oid));
    CHECK(ids.size() == 1 && ids[0] == lo);

    // Under a lock a removed link stays until the last lock goes, and
    // the queries made after the removal do not see it.
    lock = linkMan->Lock();
    query = rel->Query(a, LINKOBJ_WILDCARD);
    CHECK(rel->Remove(l2) == S_OK);
    CHECK(rel->Get(l2, &link));
    ids = IDs(rel->Query(a, LINKOBJ_WILDCARD));
    CHECK(ids.size() == 1 && ids[0] == l1);
    l4 = rel->Add(a, x);
    // Born after the first query took its lock.
    ids = IDs(query);
    CHECK(ids.size() == 2 && ids[0] == l1 && ids[1] == l2);
    CHECK(linkMan->GetLockCount() == 1);
    linkMan->Unlock(lock);
    CHECK(linkMan->GetLockCount() == 0);
    CHECK(!rel->Get(l2, &link) && rel->GetData(l2) == NULL);
    ids = IDs(rel->Query(a, LINKOBJ_WILDCARD));
    CHECK(ids.size() == 2 && ids[0] == l1 && ids[1] == l4);
    // The free index is taken again.
    l2 = rel->Add(c, a);
    CHECK(l2 == LINKID_MAKE(id, kLinkMission, 1));
    s_Log.clear();

    // A deleted object takes its links along.
    CHECK(objSys->Destroy(c) == S_OK);
    CHECK(!rel->Get(l2, &link) && !rel->Get(l3, &link));
    CHECK(IDs(rel->Query(LINKOBJ_WILDCARD, c)).empty());
    CHECK(rel->Get(l1, &link));
    CHECK(Expect(Fmt("r4:%d>%d r8:%d>%d r4:%d>%d r8:%d>%d ", c, a, c, a, b, c, b, c).c_str()));

    CHECK(LinkDestroyMany(LinkQuery(a, LINKOBJ_WILDCARD, id)) == S_OK);
    CHECK(Expect(Fmt("r4:%d>%d r8:%d>%d r4:%d>%d r8:%d>%d ", a, b, a, b, a, x, a, x).c_str()));
    CHECK(IDs(rel->Query(a, LINKOBJ_WILDCARD)).empty() && rel->Get(lx, &link));

    objSys->Destroy(a);
    objSys->Destroy(b);
    objSys->Destroy(x);
    objSys->Destroy(y);
    CHECK(!rel->Get(lx, &link) && !other->Get(lo, &link));
    linkMan->RemoveRelation(id);
    linkMan->RemoveRelation(oid);
    other->Release();
    rel->Release();
}

static void TestSaveLoad(IObjectSystem *objSys, ILinkManager *linkMan)
{
    sRelationDesc rd = RelDesc("TestSave", 0, 3), td = RelDesc("TestTrans", kRelationTransient);
    sRelationDataDesc dd = DataDesc(4), nd = DataDesc(0);
    IRelation *rel = CreateStandardRelation(&rd, &dd, kQCaseSetSourceKnown);
    IRelation *trans = CreateStandardRelation(&td, &nd, kQCaseSetSourceKnown);
    ObjID x = objSys->Create(ROOT_ARCHETYPE, kObjectAbstract);
    ObjID a = objSys->Create(ROOT_ARCHETYPE, kObjectConcrete), b = objSys->Create(ROOT_ARCHETYPE, kObjectConcrete);
    int value = 0x11223344;
    LinkID l1, l2, l3;
    const std::vector<uchar> *block;
    cMemTagFile file;
    sLink link;

    l1 = rel->AddFull(a, b, &value);
    value = 5;
    l2 = rel->AddFull(x, a, &value);
    l3 = trans->Add(a, b);
    CHECK(objSys->DatabaseNotify(kObjNotifySave | kObjParts, &file) == S_OK);
    CHECK(file.m_Blocks.count("Relations") == 1 && file.m_Blocks.count("L$TestTrans") == 0);
    CHECK(file.m_Blocks["Relations"].size() % 32 == 0);
    CHECK(file.m_Blocks.count("L$TestSave") == 1 && file.m_Blocks.count("LD$TestSave") == 1);
    CHECK(file.m_Versions["L$TestSave"].major == 2 && file.m_Versions["L$TestSave"].minor == 3);
    // id, source, dest, flavor; the data block: ops version, then id and
    // data.
    block = &file.m_Blocks["L$TestSave"];
    CHECK(block->size() == 2 * 14);
    // Only links between two abstract objects go to partition 0.
    CHECK(l2 == LINKID_MAKE(rel->GetID(), kLinkMission, 1));
    CHECK(ThiefReadLE32(&(*block)[0]) == (ulong)l1 && (ObjID)ThiefReadLE32(&(*block)[4]) == a
          && (ObjID)ThiefReadLE32(&(*block)[8]) == b && (short)((*block)[12] | ((*block)[13] << 8)) == rel->GetID());
    block = &file.m_Blocks["LD$TestSave"];
    CHECK(block->size() == 4 + 2 * 8);

    objSys->Reset();
    CHECK(!rel->Get(l1, &link) && !trans->Get(l3, &link));
    file.m_bWriting = FALSE;
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjParts, &file) == S_OK);
    CHECK(objSys->DatabaseNotify(kObjNotifyPostLoad | kObjParts, NULL) == S_OK);
    CHECK(rel->Get(l1, &link) && link.source == a && link.dest == b);
    CHECK(rel->Get(l2, &link) && link.source == x && link.dest == a);
    CHECK(*(int *)rel->GetData(l1) == 0x11223344 && *(int *)rel->GetData(l2) == 5);
    CHECK(IDs(rel->Query(a, LINKOBJ_WILDCARD)).size() == 1);
    CHECK(!trans->Get(l3, &link));

    objSys->Reset();
    linkMan->RemoveRelation(rel->GetID());
    linkMan->RemoveRelation(trans->GetID());
    trans->Release();
    rel->Release();
}

// The data of a relation whose ops write a version of their own (class
// ops in 1.37): records of the size the blocks show.
class cVersionedTestOps : public cFixedSizeDataOps {
public:
    cVersionedTestOps(int size, int version) : cFixedSizeDataOps(size), m_nVersion(version) {}
    virtual int Version() { return m_nVersion; }
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int) { return cFixedSizeDataOps::Read(value, file, m_nSize); }

private:
    int m_nVersion;
};

// A relation of the game files: its links (14-byte records) and data.
struct sFileRelation {
    std::string name;
    ulong version;
    ulong opsVersion;
    long dataSize;  // -1: no links with data seen
    int records;
    std::map<LinkID, std::vector<uchar> > data;
    IRelation *rel;
    IDataOps *ops;
};

static std::vector<std::string> RelationNames(const char *path)
{
    static const TagFileTag tag = { "Relations" };
    std::vector<std::string> names;
    TagVersion version = { 1, 0 };
    ITagFile *file = TagFileOpen(path, kTagOpenRead);
    char name[33];

    if (file == NULL)
        return names;
    if (file->OpenBlock(&tag, &version) >= 0) {
        while (file->TellFromEnd() > 0) {
            file->Read(name, 32);
            name[32] = '\0';
            names.push_back(name);
        }
        file->CloseBlock();
    }
    file->Release();
    return names;
}

// Counts the L$ records and collects the LD$ data of one file. The
// relation IDs of the file are its Relations order.
static void ScanFile(const char *path, std::vector<sFileRelation> &rels, int abstractOnly)
{
    std::vector<std::string> names = RelationNames(path);
    std::map<LinkID, int> loaded;
    ITagFile *file = TagFileOpen(path, kTagOpenRead);
    TagFileTag tag;
    TagVersion version;
    uchar buffer[16];
    ulong n, i, j, k, size;

    for (i = 0; i < names.size(); ++i) {
        for (j = 0; j < rels.size(); ++j) {
            if (rels[j].name == names[i])
                break;
        }
        if (j == rels.size()) {
            sFileRelation rel;

            rel.name = names[i];
            rel.version = 0;
            rel.opsVersion = 0;
            rel.dataSize = -1;
            rel.records = 0;
            rel.rel = NULL;
            rel.ops = NULL;
            rels.push_back(rel);
        }
        sFileRelation &rel = rels[j];

        memset(&tag, 0, sizeof(tag));
        snprintf(tag.label, sizeof(tag.label), "L$%s", rel.name.c_str());
        version.major = 2;
        version.minor = 0x7FFFFFFF;
        if (file->OpenBlock(&tag, &version) < 0)
            continue;
        rel.version = version.minor;
        n = file->TellFromEnd() / 14;
        loaded.clear();
        for (k = 0; k < n; ++k) {
            file->Read((char *)buffer, 14);
            // The game system loads before any concrete object exists:
            // its links to one are dropped (as in 1.37).
            if (!abstractOnly || ((long)ThiefReadLE32(buffer + 4) < 0 && (long)ThiefReadLE32(buffer + 8) < 0)) {
                ++rel.records;
                loaded[(LinkID)ThiefReadLE32(buffer)] = 1;
            }
        }
        file->CloseBlock();
        snprintf(tag.label, sizeof(tag.label), "LD$%s", rel.name.c_str());
        version.minor = 0x7FFFFFFF;
        if (n == 0 || file->OpenBlock(&tag, &version) < 0)
            continue;
        // A relation without data writes the ops version only.
        if (file->TellFromEnd() <= 4) {
            file->CloseBlock();
            continue;
        }
        size = (file->TellFromEnd() - 4) / n - 4;
        CHECK(rel.dataSize == -1 || rel.dataSize == (long)size);
        rel.dataSize = size;
        file->Read((char *)buffer, 4);
        rel.opsVersion = ThiefReadLE32(buffer);
        while (file->TellFromEnd() >= 4 + size) {
            std::vector<uchar> data(size);
            LinkID id;

            file->Read((char *)buffer, 4);
            id = (LinkID)ThiefReadLE32(buffer);
            if (size > 0)
                file->Read((char *)&data[0], size);
            if (loaded.count(id))
                rel.data[id] = data;
        }
        file->CloseBlock();
    }
    file->Release();
}

// Every relation of the files as a standard relation (the descriptions
// are the port's: 1.37's own come with the modules that make them).
static void TestGameData(IObjectSystem *objSys, ILinkManager *linkMan)
{
    std::vector<sFileRelation> rels;
    int links = 0, records = 0, data = 0, dataOK = 0;
    IObjectQuery *objs;
    ITagFile *file;
    uint i;

    ScanFile("dark.gam", rels, TRUE);
    ScanFile("miss1.mis", rels, FALSE);
    if (rels.empty()) {
        printf("  (no dark.gam: game data part skipped)\n");
        return;
    }
    for (i = 0; i < rels.size(); ++i) {
        sRelationDesc desc = RelDesc(rels[i].name.c_str(), 0, rels[i].version);
        sRelationDataDesc ddesc = DataDesc(rels[i].dataSize > 0 ? rels[i].dataSize : 0);

        if (rels[i].dataSize > 0 && rels[i].opsVersion != (ulong)rels[i].dataSize)
            ddesc.data_ops = new cVersionedTestOps(rels[i].dataSize, rels[i].opsVersion);

        rels[i].rel = CreateStandardRelation(&desc, &ddesc, kQCaseSetSourceKnown | kQCaseSetDestKnown);
        CHECK(rels[i].rel->GetID() > 0);
        // The relation keeps the description's ops pointer.
        rels[i].ops = ddesc.data_ops;
    }
    objSys->Reset();
    file = TagFileOpen("dark.gam", kTagOpenRead);
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjPartAbstract, file) == S_OK);
    file->Release();
    // As dbMergeLoadTagFile: each file's load ends in its post-load (the
    // mission's object map finds the game system's names through it).
    CHECK(objSys->DatabaseNotify(kObjNotifyPostLoad | kObjPartAbstract, NULL) == S_OK);
    file = TagFileOpen("miss1.mis", kTagOpenRead);
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjPartConcrete, file) == S_OK);
    file->Release();
    CHECK(objSys->DatabaseNotify(kObjNotifyPostLoad | kObjPartConcrete, NULL) == S_OK);

    for (i = 0; i < rels.size(); ++i) {
        sFileRelation &rel = rels[i];
        RelationID id = rel.rel->GetID();
        std::map<LinkID, std::vector<uchar> >::iterator it;
        int count = 0, byDest = 0;
        ILinkQuery *query;
        ObjID obj;
        void *value;

        objs = objSys->Iter(kObjectAll);
        for (; !objs->Done(); objs->Next()) {
            obj = objs->Object();
            for (query = rel.rel->Query(obj, LINKOBJ_WILDCARD); !query->Done(); query->Next())
                ++count;
            query->Release();
            for (query = rel.rel->Query(LINKOBJ_WILDCARD, obj); !query->Done(); query->Next())
                ++byDest;
            query->Release();
        }
        objs->Release();
        if (count != rel.records || byDest != count)
            printf("  %-12s %4d links, %4d by dest (records: %d)\n", rel.name.c_str(), count, byDest, rel.records);
        CHECK(count == rel.records && byDest == count);
        links += count;
        records += rel.records;
        for (it = rel.data.begin(); it != rel.data.end(); ++it) {
            ++data;
            value = rel.rel->GetData(LINKID_MAKE2(id, it->first));
            if (value != NULL && (it->second.empty() || memcmp(value, &it->second[0], it->second.size()) == 0))
                ++dataOK;
        }
    }
    printf("  %d relations, %d links (records: %d), %d/%d data match\n", (int)rels.size(), links, records, dataOK,
           data);
    CHECK(links == records && links > 0 && dataOK == data);

    objSys->Reset();
    for (i = 0; i < rels.size(); ++i) {
        linkMan->RemoveRelation(rels[i].rel->GetID());
        rels[i].rel->Release();
        SafeRelease(rels[i].ops);
    }
}

int main()
{
    static const sPropertyDesc symDesc = { "SymName", 0xC1 };
    IInvStringProperty *symName;
    IAggregate *aggregate;
    IObjectSystem *objSys;
    ILinkManager *linkMan;

    config_init();
    config_set_int("obj_min", -6143);
    config_set_int("obj_max", 2041);

    CHECK(AppAggregateCreate(&IID_IAggregate) == S_OK);
    aggregate = AppGetObj(IAggregate);
    s_pOuter = aggregate;
    CHECK(PropertyManagerCreate() == S_OK);
    CHECK(LinkManagerCreate() == S_OK);
    CHECK(ObjectSystemCreate() == S_OK);
    AddFake(aggregate, &IID_ITraitManager, "IID_ITraitManager", &s_TraitMan);
    aggregate->Init();
    aggregate->Release();
    objSys = AppGetObj(IObjectSystem);
    linkMan = AppGetObj(ILinkManager);
    CHECK(objSys != NULL && linkMan != NULL && g_pLinkMan != NULL);
    symName = CreateInvStringProperty(&symDesc, kPropertyImplHash);
    objSys->Reset();
    objSys->DatabaseNotify(kObjNotifyDefault, NULL);

    TestRelations(linkMan);
    TestLinks(objSys, linkMan);
    TestSaveLoad(objSys, linkMan);
    if (getenv("THIEF_ROOT") != NULL)
        TestGameData(objSys, linkMan);

    symName->Release();
    linkMan->Release();
    objSys->Release();
    printf("%s: %d failure(s), %d CriticalMsg(s)\n", s_nFailures == 0 ? "PASS" : "FAIL", s_nFailures, s_nCritical);
    AppOnExit();
    CHECK(g_pLinkMan == NULL);
    return s_nFailures != 0;
}
