// Thief PPC host test: the object system core (Dark/objsys.cpp,
// objquery.cpp, objremap.cpp) against the behaviour read from Dromed.exe
// 1.37, with fake property, link and trait managers in the aggregate:
// the ID space from obj_min/obj_max, abstract and concrete ID allocation
// and reuse, the notification order (managers before listeners, after
// them for deletions, the trait manager first for kObjNotifyDefault),
// destroy while locked, cloning, the queries, names, partitions, an
// "ObjVec"/"OBJ_MAP" save and load with remapping, and the ObjVec blocks
// of dark.gam and miss1.mis.
//
//   tools/host_run.sh --build-only
//   g++ -m32 -g -std=gnu++98 -iquote retro68/Dark -iquote retro68/Tech/comtools \
//       -iquote retro68/Tech/cpptools -iquote retro68/Tech/lg -iquote retro68/Tech/appcore \
//       -iquote retro68/Tech/config -iquote retro68/Tech/tagfile -iquote retro68/Platform \
//       -idirafter retro68/Platform/win32-include tests/host/objsys_test.cpp \
//       .host-out/obj/Dark_objsys.cpp.o .host-out/obj/Dark_objquery.cpp.o \
//       .host-out/obj/Dark_objremap.cpp.o .host-out/obj/Dark_propguid.cpp.o \
//       .host-out/obj/Dark_linkguid.cpp.o .host-out/obj/Dark_traitiid.cpp.o \
//       .host-out/obj/Tech_comtools_*.o .host-out/obj/Tech_cpptools_*.o \
//       .host-out/obj/Tech_lg_appagg.cpp.o .host-out/obj/Tech_lg_hashfns.cpp.o \
//       .host-out/obj/Tech_lg_lglog.cpp.o .host-out/obj/Tech_appcore_appcore.cpp.o \
//       .host-out/obj/Tech_config_*.o .host-out/obj/Tech_tagfile_*.o \
//       .host-out/obj/Tech_dstruct_hash.c.o .host-out/obj/Platform_msvc_qsort.c.o \
//       .host-out/obj/Platform_win32_file.c.o .host-out/obj/Platform_thief_trace.c.o \
//       .host-out/obj/Platform_win32_ini.c.o .host-out/obj/Platform_win32_mapping.c.o \
//       -o objsys_test
//   THIEF_ROOT="$THIEF_INSTALL_DIR" ./objsys_test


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
#include "iobjsys.h"
#include "linkman.h"
#include "netprops.h"
#include "objremap.h"
#include "osysbase.h"
#include "playrobj.h"
#include "propface.h"
#include "propman.h"
#include "tagfile.h"
#include "traitman.h"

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

#define CHECK(condition)                                               \
    do {                                                               \
        if (!(condition)) {                                            \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++s_nFailures;                                             \
        }                                                              \
    } while (0)

static void Log(const char *format, ...)
{
    char buffer[64];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    s_Log += buffer;
    s_Log += ' ';
}

static int Expect(const char *expected)
{
    if (s_Log == expected)
        return TRUE;
    printf("  log:      %s\n  expected: %s\n", s_Log.c_str(), expected);
    return FALSE;
}

// Stand-ins of the modules that are not part of this test.
ObjID gPlayerObj;
int ObjNetworkCategory(ObjID)
{
    return kObjNetworkNone;
}

// Properties: a map per property; the string one also answers GetObj.
class cFakeProp : public IInvStringProperty, public IBoolProperty {
public:
    cFakeProp(const char *name, ulong flags) : m_bAnyName(FALSE), m_nRefs(1)
    {
        memset(&m_Desc, 0, sizeof(m_Desc));
        strncpy(m_Desc.name, name, sizeof(m_Desc.name) - 1);
        m_Desc.flags = flags;
    }

    IInvStringProperty *Str() { return this; }
    IBoolProperty *Bool() { return this; }

    // IUnknown (both bases share these)
    virtual HRESULT QueryInterface(REFIID id, void **ppObject)
    {
        if (IsEqualGUID(id, &IID_IInvStringProperty)) {
            *ppObject = Str();
            AddRef();
            return S_OK;
        }
        *ppObject = NULL;
        return E_NOINTERFACE;
    }
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release() { return --m_nRefs; }

    virtual const sPropertyDesc *Describe() { return &m_Desc; }
    virtual PropertyID GetID() { return 0; }
    virtual const sPropertyTypeDesc *DescribeType() { return NULL; }
    virtual HRESULT Create(ObjID) { return S_OK; }
    virtual HRESULT Copy(ObjID to, ObjID from)
    {
        Log("copy:%s:%d<%d", m_Desc.name, to, from);
        return S_OK;
    }
    virtual HRESULT Delete(ObjID obj)
    {
        m_Ints.erase(obj);
        m_Strings.erase(obj);
        return S_OK;
    }
    virtual int IsRelevant(ObjID obj) { return IsSimplyRelevant(obj); }
    virtual int IsSimplyRelevant(ObjID obj) { return m_Ints.count(obj) != 0 || m_Strings.count(obj) != 0; }
    virtual int Touch(ObjID) { return FALSE; }
    virtual void Notify(ePropertyNotifyMsg, PropNotifyData) {}
    virtual PropListenerHandle Listen(PropertyListenMsgSet, PropertyListenFunc, PropListenerData) { return 0; }
    virtual HRESULT Unlisten(PropListenerHandle) { return S_OK; }
    virtual void IterStart(sPropertyObjIter *iter)
    {
        iter->next = 0;
        iter->state[0] = new std::map<ObjID, int>::iterator(m_Ints.begin());
    }
    virtual int IterNext(sPropertyObjIter *iter, ObjID *next)
    {
        int value;
        return IterNextValue(iter, next, &value);
    }
    virtual void IterStop(sPropertyObjIter *iter) { delete (std::map<ObjID, int>::iterator *)iter->state[0]; }

    // IBoolProperty
    virtual HRESULT Set(ObjID obj, int value)
    {
        m_Ints[obj] = value;
        return S_OK;
    }
    virtual int TouchValue(ObjID, int) { return FALSE; }
    virtual int Get(ObjID obj, int *value)
    {
        if (m_Ints.count(obj) == 0)
            return FALSE;
        *value = m_Ints[obj];
        return TRUE;
    }
    virtual int GetSimple(ObjID obj, int *value) { return Get(obj, value); }
    virtual int IterNextValue(sPropertyObjIter *iter, ObjID *next, int *value)
    {
        std::map<ObjID, int>::iterator &it = *(std::map<ObjID, int>::iterator *)iter->state[0];

        if (it == m_Ints.end())
            return FALSE;
        *next = it->first;
        *value = it->second;
        ++it;
        return TRUE;
    }

    // IInvStringProperty
    virtual HRESULT Set(ObjID obj, const char *value)
    {
        m_Strings[obj] = value;
        return S_OK;
    }
    virtual int TouchValue(ObjID, const char *) { return FALSE; }
    virtual int Get(ObjID obj, const char **value)
    {
        if (m_Strings.count(obj) == 0)
            return FALSE;
        *value = m_Strings[obj].c_str();
        return TRUE;
    }
    virtual int GetSimple(ObjID obj, const char **value) { return Get(obj, value); }
    virtual int IterNextValue(sPropertyObjIter *, ObjID *, const char **) { return FALSE; }
    virtual int GetObj(const char *value, ObjID *obj)
    {
        std::map<ObjID, std::string>::iterator it;

        if (m_bAnyName) {
            *obj = ROOT_ARCHETYPE;
            return TRUE;
        }
        for (it = m_Strings.begin(); it != m_Strings.end(); ++it) {
            if (it->second == value) {
                *obj = it->first;
                return TRUE;
            }
        }
        return FALSE;
    }

    std::map<ObjID, int> m_Ints;
    std::map<ObjID, std::string> m_Strings;
    int m_bAnyName; // every name is found (as the root archetype)

private:
    sPropertyDesc m_Desc;
    ulong m_nRefs;
};

static cFakeProp s_SymName("SymName", 0);
static cFakeProp s_Cloney("Cloney", 0);
static cFakeProp s_NoClone("NoClone", kPropertyNoClone);
static cFakeProp *s_pTransient;
static cFakeProp *s_pImmobile;

IBoolProperty *CreateBoolProperty(const sPropertyDesc *desc, ePropertyImpl impl)
{
    cFakeProp *prop = new cFakeProp(desc->name, desc->flags);

    CHECK(impl == kPropertyImplSparseHash);
    if (strcmp(desc->name, "Transient") == 0)
        s_pTransient = prop;
    else if (strcmp(desc->name, "Immobile") == 0)
        s_pImmobile = prop;
    return prop->Bool();
}

// The managers forward IUnknown to the aggregate.
static IUnknown *s_pOuter;

static const char *MsgName(ulong msg)
{
    static char buffer[16];

    switch (NOTIFY_MSG(msg)) {
    case kObjNotifyCreate: return "cr";
    case kObjNotifyDelete: return "del";
    case kObjNotifyLoadObj: return "ld";
    case kObjNotifyBeginCreate: return "bc";
    case kObjNotifyReset: return "RESET";
    case kObjNotifyLoad: return "LOAD";
    case kObjNotifySave: return "SAVE";
    case kObjNotifyDefault: return "DEFAULT";
    case kObjNotifyPostLoad: return "POSTLOAD";
    }
    sprintf(buffer, "%lx", msg);
    return buffer;
}

static void LogNotify(char who, ulong msg, void *data)
{
    if (msg & kObjNotifyDatabase)
        Log("%c%s", who, MsgName(msg));
    else
        Log("%c%s%d", who, MsgName(msg), (int)(long)data);
}

class cFakePropMan : public IPropertyManager {
public:
    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return s_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return s_pOuter->AddRef(); }
    virtual ULONG Release() { return s_pOuter->Release(); }
    virtual IProperty *GetProperty(PropertyID) { return NULL; }
    virtual IProperty *GetPropertyNamed(const char *name)
    {
        if (strcmp(name, "SymName") == 0) {
            s_SymName.AddRef();
            return s_SymName.Str();
        }
        return NULL;
    }
    virtual HRESULT Notify(ePropertyNotifyMsg msg, PropNotifyData data)
    {
        if (m_bLog)
            LogNotify('P', msg, data);
        return S_OK;
    }
    virtual HRESULT BeginIter(sPropertyIter *iter)
    {
        iter->id = 0;
        return S_OK;
    }
    virtual IProperty *NextIter(sPropertyIter *iter)
    {
        cFakeProp *props[] = { &s_Cloney, &s_NoClone };

        if (iter->id >= 2)
            return NULL;
        props[iter->id]->AddRef();
        return props[iter->id++]->Str();
    }
    virtual int AddProperty(IProperty *, PropertyID *) { return FALSE; }
    virtual int DelProperty(IProperty *) { return FALSE; }

    int m_bLog;
};

class cFakeLinkMan : public ILinkManager {
public:
    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return s_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return s_pOuter->AddRef(); }
    virtual ULONG Release() { return s_pOuter->Release(); }
    virtual IRelation *GetRelation(RelationID) { return NULL; }
    virtual IRelation *GetRelationNamed(const char *) { return NULL; }
    virtual HRESULT Notify(eRelationNotifyMsg msg, RelationNotifyData data)
    {
        if (m_bLog)
            LogNotify('L', msg, data);
        return S_OK;
    }
    virtual HRESULT IterStart(sRelationIter *) { return S_OK; }
    virtual int IterNext(sRelationIter *, RelationID *) { return FALSE; }
    virtual HRESULT IterStop(sRelationIter *) { return S_OK; }
    virtual LinkID Add(ObjID, ObjID, RelationID) { return 0; }
    virtual LinkID AddFull(ObjID, ObjID, RelationID, void *) { return 0; }
    virtual HRESULT Remove(LinkID) { return S_OK; }
    virtual int Get(LinkID, sLink *) { return FALSE; }
    virtual HRESULT SetData(LinkID, void *) { return S_OK; }
    virtual void *GetData(LinkID) { return NULL; }
    virtual ILinkQuery *Query(ObjID, ObjID, RelationID) { return NULL; }
    virtual LinkID RemapOnLoad(LinkID id) { return id; }
    virtual LinkID GetSingleLink(RelationID, ObjID, ObjID) { return 0; }
    virtual int AnyLinks(RelationID, ObjID, ObjID) { return FALSE; }
    virtual HRESULT AddRelation(IRelation *) { return S_OK; }
    virtual HRESULT RemoveRelation(RelationID) { return S_OK; }
    virtual HRESULT ReplaceRelation(RelationID, IRelation *) { return S_OK; }
    virtual HRESULT AddQueryDB(IRelationQueryDatabase *, ulong) { return S_OK; }
    virtual HRESULT RemoveQueryDB(IRelationQueryDatabase *, ulong) { return S_OK; }
    virtual HRESULT Lock() { return S_OK; }
    virtual HRESULT Unlock() { return S_OK; }
    virtual long GetLockCount() { return 0; }
    virtual int LinkValid(LinkID, int) { return FALSE; }
    virtual int LinkBirth(LinkID) { return 0; }
    virtual int LinkDeath(LinkID) { return 0; }

    int m_bLog;
};

// The donors of the object being cloned: its archetype (priority 0) and
// metaproperty -50 at priority 5.
class cFakeDonorQuery : public IDonorQuery {
public:
    cFakeDonorQuery(ObjID archetype) : m_nRefs(1), m_nIndex(0), m_Archetype(archetype) {}
    virtual ~cFakeDonorQuery() {}
    virtual HRESULT QueryInterface(REFIID id, void **ppObject)
    {
        if (IsEqualGUID(id, &IID_IDonorQuery)) {
            *ppObject = this;
            AddRef();
            return S_OK;
        }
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
    virtual int Done() { return m_nIndex >= 2; }
    virtual ObjID Object() { return m_nIndex == 0 ? m_Archetype : -50; }
    virtual HRESULT Next()
    {
        ++m_nIndex;
        return S_OK;
    }
    virtual tDonorPriority Priority() { return m_nIndex == 0 ? 0 : 5; }

private:
    ulong m_nRefs;
    int m_nIndex;
    ObjID m_Archetype;
};

class cFakeTraitMan : public ITraitManager {
public:
    cFakeTraitMan() : m_bLog(FALSE), m_Missing(OBJ_NULL) {}
    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return s_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return s_pOuter->AddRef(); }
    virtual ULONG Release() { return s_pOuter->Release(); }
    virtual HRESULT CreateBaseArchetype(const char *name, ObjID *archetype)
    {
        if (m_Missing == OBJ_NULL)
            m_Missing = CreateArchetype(name, ROOT_ARCHETYPE);
        *archetype = m_Missing;
        return S_OK;
    }
    virtual ObjID CreateArchetype(const char *name, ObjID parent)
    {
        IObjectSystem *objSys = AppGetObj(IObjectSystem);
        ObjID obj = objSys->Create(parent, kObjectAbstract);

        objSys->NameObject(obj, name);
        objSys->Release();
        return obj;
    }
    virtual ObjID CreateConcreteArchetype(const char *, ObjID) { return OBJ_NULL; }
    virtual ObjID GetArchetype(ObjID obj) { return m_Archetypes.count(obj) ? m_Archetypes[obj] : OBJ_NULL; }
    virtual HRESULT SetArchetype(ObjID, ObjID) { return S_OK; }
    virtual int IsArchetype(ObjID obj) { return obj < 0; }
    virtual ObjID RootMetaProperty() { return OBJ_NULL; }
    virtual ObjID CreateMetaProperty(const char *, ObjID) { return OBJ_NULL; }
    virtual int IsMetaProperty(ObjID) { return FALSE; }
    virtual HRESULT AddObjMetaProperty(ObjID, ObjID) { return S_OK; }
    virtual HRESULT AddObjMetaPropertyPrioritized(ObjID obj, ObjID meta, tMetaPropertyPriority priority)
    {
        Log("meta:%d+%d@%d", obj, meta, priority);
        return S_OK;
    }
    virtual HRESULT RemoveObjMetaProperty(ObjID, ObjID) { return S_OK; }
    virtual HRESULT RemoveObjMetaPropertyPrioritized(ObjID, ObjID, tMetaPropertyPriority) { return S_OK; }
    virtual int ObjHasDonor(ObjID, ObjID) { return FALSE; }
    virtual int ObjHasDonorIntrinsically(ObjID, ObjID) { return FALSE; }
    virtual int ObjIsDonor(ObjID obj) { return obj < 0 || m_Donors.count(obj) != 0; }
    virtual IObjectQuery *Query(ObjID obj, eTraitQueryType type)
    {
        CHECK(type == kTraitQueryDonors);
        return new cFakeDonorQuery(GetArchetype(obj));
    }
    virtual ITrait *CreateTrait(const sTraitDesc *, const sTraitPredicate *) { return NULL; }
    virtual HRESULT Listen(HierarchyListenFunc, HierarchyListenerData) { return S_OK; }
    virtual HRESULT AddObject(ObjID obj, ObjID archetype)
    {
        m_Archetypes[obj] = archetype;
        if (m_bLog)
            Log("add:%d:%d", obj, archetype);
        return S_OK;
    }
    virtual HRESULT RemoveObject(ObjID) { return S_OK; }
    virtual HRESULT Notify(eObjNotifyMsg msg, ObjNotifyData data)
    {
        if (m_bLog)
            LogNotify('T', msg, data);
        return S_OK;
    }

    int m_bLog;
    ObjID m_Missing;
    std::map<ObjID, ObjID> m_Archetypes;
    std::map<ObjID, int> m_Donors;
};

static cFakePropMan s_PropMan;
static cFakeLinkMan s_LinkMan;
static cFakeTraitMan s_TraitMan;

static void SetLogging(int on)
{
    s_PropMan.m_bLog = on;
    s_LinkMan.m_bLog = on;
    s_TraitMan.m_bLog = on;
    s_Log.clear();
}

static void Listener(ObjID obj, eObjNotifyMsg msg, void *data)
{
    CHECK(data == (void *)0x1234);
    Log("O%s%d", MsgName(msg), obj);
}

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
    virtual long Seek(ulong, TagFileSeekMode) { return E_FAIL; }
    virtual ulong Tell() { return m_nPos; }
    virtual ulong TellFromEnd() { return m_pBlock->size() - m_nPos; }
    virtual long Read(char *buffer, int length)
    {
        if ((ulong)length > TellFromEnd())
            length = TellFromEnd();
        memcpy(buffer, &(*m_pBlock)[m_nPos], length);
        m_nPos += length;
        return length;
    }
    virtual long Write(const char *buffer, int length)
    {
        m_pBlock->insert(m_pBlock->end(), buffer, buffer + length);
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

static std::string Objects(IObjectSystem *objSys, eObjConcreteness which)
{
    IObjectQuery *query = objSys->Iter(which);
    std::string result;
    char buffer[16];

    for (; !query->Done(); query->Next()) {
        sprintf(buffer, "%d ", query->Object());
        result += buffer;
    }
    query->Release();
    return result;
}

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

static int CountConcreteBits(ITagFile *file)
{
    static const TagFileTag tag = { "ObjVec" };
    TagVersion version = { 0, 2 };
    ObjID minObj, maxObj, obj;
    std::vector<uchar> bits;
    int count = 0;

    if (file->OpenBlock(&tag, &version) < 0)
        return -1;
    minObj = TagFileReadLE32(file);
    maxObj = TagFileReadLE32(file);
    bits.resize((maxObj - minObj + 7) / 8);
    file->Read((char *)&bits[0], bits.size());
    file->CloseBlock();
    for (obj = 1; obj < maxObj; ++obj)
        count += (bits[(obj - minObj) / 8] >> ((obj - minObj) % 8)) & 1;
    return count;
}

static int Count(IObjectSystem *objSys, eObjConcreteness which)
{
    IObjectQuery *query = objSys->Iter(which);
    int count = 0;

    for (; !query->Done(); query->Next())
        ++count;
    query->Release();
    return count;
}

// The files are opened below THIEF_ROOT (the installation).
static void TestGameData(IObjectSystem *objSys)
{
    std::string gam = "dark.gam", mis = "miss1.mis";
    ITagFile *file;
    int concrete;

    SetLogging(FALSE);
    objSys->Reset();
    file = TagFileOpen(gam.c_str(), kTagOpenRead);
    if (file == NULL) {
        printf("  (no %s: game data part skipped)\n", gam.c_str());
        return;
    }
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjPartAbstract, file) == S_OK);
    file->Release();
    printf("  dark.gam: %d abstract objects\n", Count(objSys, kObjectAbstract));
    CHECK(Count(objSys, kObjectAbstract) > 100);
    CHECK(Count(objSys, kObjectConcrete) == 0);

    file = TagFileOpen(mis.c_str(), kTagOpenRead);
    CHECK(file != NULL);
    if (file == NULL)
        return;
    concrete = CountConcreteBits(file);
    // The fake has no gamesys names: OBJ_MAP's names all find the root
    // archetype. The concrete IDs load unmoved.
    s_SymName.m_bAnyName = TRUE;
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjPartConcrete, file) == S_OK);
    file->Release();
    printf("  miss1.mis: %d concrete objects (ObjVec has %d)\n", Count(objSys, kObjectConcrete), concrete);
    CHECK(concrete > 100);
    CHECK(Count(objSys, kObjectConcrete) == concrete);
    CHECK(ObjRemapOnLoad(5) == 5);
    CHECK(ObjRemapOnLoad(-3) == ROOT_ARCHETYPE);
    s_SymName.m_bAnyName = FALSE;
}

int main()
{
    IAggregate *aggregate;
    IObjectSystem *objSys;
    sObjListenerDesc listener = { Listener, (void *)0x1234 };
    sObjPartitionFilter filter;
    tObjListenerHandle handle;
    ObjID archetype, a, b, c, d, clone;
    cMemTagFile file;
    const char *name;

    config_init();
    config_set_int("obj_min", -6143);
    config_set_int("obj_max", 2041);

    CHECK(AppAggregateCreate(&IID_IAggregate) == S_OK);
    aggregate = AppGetObj(IAggregate);
    s_pOuter = aggregate;
    CHECK(ObjectSystemCreate() == S_OK);
    AddFake(aggregate, &IID_IPropertyManager, "IID_IPropertyManager", &s_PropMan);
    AddFake(aggregate, &IID_ILinkManager, "IID_ILinkManager", &s_LinkMan);
    AddFake(aggregate, &IID_ITraitManager, "IID_ITraitManager", &s_TraitMan);
    aggregate->Init();
    aggregate->Release();
    objSys = AppGetObj(IObjectSystem);
    CHECK(objSys != NULL);

    // The space is rounded out to multiples of 8.
    CHECK(objSys->MinObjID() == -6144);
    CHECK(objSys->MaxObjID() == 2048);
    CHECK(s_pTransient != NULL && s_pImmobile != NULL);

    // Init leaves the bits as allocated (1.37 too): the engine resets the
    // database first. Then the default database: the trait manager first.
    SetLogging(TRUE);
    CHECK(objSys->Reset() == S_OK);
    CHECK(Expect("LRESET PRESET TRESET "));
    SetLogging(TRUE);
    CHECK(objSys->DatabaseNotify(kObjNotifyDefault, NULL) == S_OK);
    CHECK(Expect("TDEFAULT LDEFAULT PDEFAULT "));
    CHECK(objSys->Exists(ROOT_ARCHETYPE));
    CHECK(!objSys->Exists(OBJ_NULL));
    CHECK(!objSys->Exists(-6145) && !objSys->Exists(2048));

    // Creation: managers, then listeners; abstract IDs count down.
    handle = objSys->Listen(&listener);
    CHECK(handle == 0);
    SetLogging(TRUE);
    archetype = objSys->Create(ROOT_ARCHETYPE, kObjectAbstract);
    CHECK(archetype == -2);
    CHECK(Expect("add:-2:-1 Pbc-2 Lbc-2 Tbc-2 Obc-2 Pcr-2 Lcr-2 Tcr-2 Ocr-2 "));
    a = objSys->Create(archetype, kObjectConcrete);
    b = objSys->Create(archetype, kObjectConcrete);
    c = objSys->Create(archetype, kObjectConcrete);
    CHECK(a == 1 && b == 2 && c == 3);
    CHECK(Objects(objSys, kObjectConcrete) == "1 2 3 ");
    CHECK(Objects(objSys, kObjectAbstract) == "-1 -2 ");
    CHECK(Objects(objSys, kObjectAll) == "1 2 3 -1 -2 ");

    // Deletion: listeners first. A freed ID below the top is reused, the
    // top one gives TopObj back.
    SetLogging(TRUE);
    CHECK(objSys->Destroy(b) == S_OK);
    CHECK(Expect("Odel2 Pdel2 Ldel2 Tdel2 "));
    CHECK(!objSys->Exists(b));
    CHECK(objSys->Create(archetype, kObjectConcrete) == 2);
    CHECK(Objects(objSys, kObjectConcrete) == "1 3 2 ");
    CHECK(objSys->Destroy(c) == S_OK);
    CHECK(objSys->Create(archetype, kObjectConcrete) == 3);
    CHECK(objSys->Destroy(OBJ_NULL) == S_FALSE);
    CHECK(objSys->Destroy(100) == E_FAIL);

    // Locked: queued once, destroyed by the last Unlock.
    CHECK(objSys->Lock() == S_OK);
    CHECK(objSys->Lock() == S_OK);
    CHECK(objSys->Destroy(a) == S_FALSE);
    CHECK(objSys->Destroy(a) == S_FALSE);
    CHECK(objSys->Exists(a));
    CHECK(objSys->Unlock() == S_FALSE);
    CHECK(objSys->Exists(a));
    SetLogging(TRUE);
    CHECK(objSys->Unlock() == S_OK);
    CHECK(Expect("Odel1 Pdel1 Ldel1 Tdel1 "));
    CHECK(!objSys->Exists(a));
    CHECK(objSys->Create(archetype, kObjectConcrete) == 1);

    // Cloning a concrete non-donor: its archetype, its donors except the
    // archetype, the clonable properties it has.
    s_Cloney.Set(3, 7);
    s_NoClone.Set(3, 7);
    SetLogging(TRUE);
    clone = objSys->Create(3, kObjectConcrete);
    CHECK(clone == 4);
    CHECK(Expect("add:4:-2 Pbc4 Lbc4 Tbc4 Obc4 meta:4+-50@5 copy:Cloney:4<3 Pcr4 Lcr4 Tcr4 Ocr4 "));
    s_TraitMan.m_Donors[3] = TRUE;
    SetLogging(TRUE);
    CHECK(objSys->Create(3, kObjectConcrete) == 5);
    CHECK(Expect("add:5:3 Pbc5 Lbc5 Tbc5 Obc5 Pcr5 Lcr5 Tcr5 Ocr5 "));
    CHECK(objSys->Unlisten(handle) == S_OK);

    // Names.
    CHECK(objSys->GetCoreProperty(kSymNameProperty) == NULL); // GetProperty(-1) the first time
    CHECK(objSys->GetCoreProperty(kSymNameProperty) == s_SymName.Str());
    CHECK(objSys->GetCoreProperty(kTransienceProperty) == s_pTransient->Bool());
    CHECK(objSys->NameObject(archetype, "Thing") == S_OK);
    name = objSys->GetName(archetype);
    CHECK(name != NULL && strcmp(name, "Thing") == 0);
    CHECK(objSys->GetObjectNamed("Thing") == archetype);
    CHECK(objSys->GetObjectNamed("Nothing") == OBJ_NULL);
    CHECK(objSys->NameObject(archetype, "") == S_OK);
    CHECK(objSys->GetName(archetype) == NULL);
    CHECK(objSys->NameObject(archetype, "Thing") == S_OK);

    // Transience, immobility and partitions.
    CHECK(objSys->SetObjTransience(5, TRUE) == S_OK);
    CHECK(objSys->ObjIsTransient(5) && !objSys->ObjIsTransient(4));
    CHECK(objSys->SetObjImmobility(4, TRUE) == S_OK);
    CHECK(objSys->ObjIsImmobile(4));
    CHECK(objSys->SetObjImmobility(4, FALSE) == S_OK);
    CHECK(!objSys->ObjIsImmobile(4));
    CHECK(objSys->ObjDefaultPartition(4) == (kObjPartConcrete | kObjPartMission));
    // The mission filter claims every object, abstract ones too.
    CHECK(objSys->ObjDefaultPartition(archetype) == (kObjPartAbstract | kObjPartMission));
    CHECK(objSys->IsObjSavePartition(4, kObjPartConcrete));
    CHECK(objSys->IsObjSavePartition(4, kObjPartConcrete | kObjPartMission));
    CHECK(!objSys->IsObjSavePartition(4, kObjPartConcrete | kObjPartTerrain));
    CHECK(!objSys->IsObjSavePartition(4, kObjPartAbstract));
    CHECK(!objSys->IsObjSavePartition(5, kObjPartConcrete)); // transient
    CHECK(objSys->IsObjLoadPartition(5, kObjPartConcrete));
    filter.func = NULL;
    filter.data = NULL;
    CHECK(objSys->SetSubPartitionFilter(kObjParts, &filter) == S_FALSE);
    CHECK(objSys->ObjHostedHere(4) == FALSE && objSys->ObjIsProxy(4) == FALSE);

    // Save: the transient object is left out, the IDs little-endian.
    SetLogging(TRUE);
    CHECK(objSys->DatabaseNotify(kObjNotifySave | kObjParts, &file) == S_OK);
    CHECK(Expect("LSAVE PSAVE TSAVE "));
    CHECK(objSys->Exists(5)); // unhidden again
    {
        std::vector<uchar> &vec = file.m_Blocks["ObjVec"];
        std::vector<uchar> &map = file.m_Blocks["OBJ_MAP"];

        CHECK(vec.size() == 8 + (2048 + 6144) / 8);
        CHECK(vec[0] == 0x00 && vec[1] == 0xE8 && vec[2] == 0xFF && vec[3] == 0xFF);
        CHECK(vec[4] == 0x00 && vec[5] == 0x08 && vec[6] == 0x00 && vec[7] == 0x00);
        CHECK(vec[8 + 6144 / 8] == 0x1E);       // 1..4, not 0 or 5
        CHECK(vec[8 + 6143 / 8] == 0xC0);       // -1, -2
        CHECK(map.size() == 4 + 4 + 6);         // -2 "Thing"
        CHECK(map[0] == 0xFE && map[4] == 6 && memcmp(&map[8], "Thing", 6) == 0);
    }

    // Load into a database that has objects 1 and 2: the saved 1..4 go to
    // the first IDs free in both, and are remapped.
    SetLogging(FALSE);
    objSys->Reset();
    // The abstract query trusts -1 without looking (BottomObj is kept).
    CHECK(Objects(objSys, kObjectConcrete) == "");
    CHECK(objSys->DatabaseNotify(kObjNotifyDefault, NULL) == S_OK);
    d = objSys->Create(ROOT_ARCHETYPE, kObjectAbstract);
    CHECK(d == -2);
    CHECK(objSys->Create(d, kObjectConcrete) == 1);
    CHECK(objSys->Create(d, kObjectConcrete) == 2);
    file.m_bWriting = FALSE;
    SetLogging(TRUE);
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjPartConcrete, &file) == S_OK);
    CHECK(Expect("LLOAD PLOAD TLOAD "));
    CHECK(Objects(objSys, kObjectConcrete) == "1 2 3 4 5 6 ");
    CHECK(ObjRemapOnLoad(1) == 5 && ObjRemapOnLoad(2) == 6);
    CHECK(ObjRemapOnLoad(3) == 3 && ObjRemapOnLoad(4) == 4);
    CHECK(ObjRemapOnLoad(-2) == -2);
    CHECK(objSys->RemapOnLoad(1) == 5);
    SetLogging(TRUE);
    CHECK(objSys->DatabaseNotify(kObjNotifyPostLoad | kObjPartConcrete, NULL) == S_OK);
    CHECK(Expect("LPOSTLOAD PPOSTLOAD TPOSTLOAD Pld5 Lld5 Tld5 Pld6 Lld6 Tld6 Pld3 Lld3 Tld3 Pld4 Lld4 Tld4 "));

    // The abstract part: a missing name becomes an archetype under
    // "Missing" and the saved -2 maps to it.
    SetLogging(FALSE);
    objSys->Reset();
    CHECK(objSys->DatabaseNotify(kObjNotifyDefault, NULL) == S_OK);
    s_SymName.m_Strings.clear();
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjParts, &file) == S_OK);
    CHECK(s_TraitMan.m_Missing != OBJ_NULL);
    CHECK(objSys->GetObjectNamed("Missing") == s_TraitMan.m_Missing);
    CHECK(ObjRemapOnLoad(-2) == objSys->GetObjectNamed("Thing"));
    CHECK(ObjRemapOnLoad(-2) != -2);

    if (getenv("THIEF_ROOT") != NULL)
        TestGameData(objSys);

    objSys->Release();
    printf("%s: %d failure(s), %d CriticalMsg(s), %d queries live\n", s_nFailures == 0 ? "PASS" : "FAIL",
           s_nFailures, s_nCritical, cBaseObjectQuery::num_outstanding);
    AppOnExit();
    return s_nFailures != 0;
}
