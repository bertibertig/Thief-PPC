// Thief PPC host test: the property system (Dark/propman.cpp, property.cpp,
// propsave.cpp, propface.cpp, strprop.cpp, nameprop.cpp and the stores)
// against the behaviour read from Dromed.exe 1.37, with the real object
// system and fake link and trait managers in the aggregate: IDs and name
// lookup, the null property, the Notify order (required properties first),
// values inherited from the archetype, listener messages, the 1.37 quirks
// of the bit-vector store, concrete-only properties (mixed store), unique
// object names, a save and load of every generic type, and the P$ blocks
// of dark.gam and miss1.mis.
//
//   tools/host_run.sh --build-only
//   O=.host-out/obj
//   g++ -m32 -g -std=gnu++98 -iquote retro68/Dark -iquote retro68/Tech/comtools \
//       -iquote retro68/Tech/cpptools -iquote retro68/Tech/lg -iquote retro68/Tech/appcore \
//       -iquote retro68/Tech/config -iquote retro68/Tech/tagfile -iquote retro68/Platform \
//       -idirafter retro68/Platform/win32-include tests/host/property_test.cpp \
//       $O/Dark_objsys.cpp.o $O/Dark_objquery.cpp.o $O/Dark_objremap.cpp.o \
//       $O/Dark_propguid.cpp.o $O/Dark_linkguid.cpp.o $O/Dark_traitiid.cpp.o \
//       $O/Dark_dataops.cpp.o $O/Dark_nameprop.cpp.o $O/Dark_property.cpp.o \
//       $O/Dark_propface.cpp.o $O/Dark_propman.cpp.o $O/Dark_propmix.cpp.o \
//       $O/Dark_propnull.cpp.o $O/Dark_propsave.cpp.o $O/Dark_propstor.cpp.o \
//       $O/Dark_strprop.cpp.o $O/Tech_comtools_*.o $O/Tech_cpptools_*.o \
//       $O/Tech_lg_appagg.cpp.o $O/Tech_lg_hashfns.cpp.o $O/Tech_lg_lglog.cpp.o \
//       $O/Tech_appcore_appcore.cpp.o $O/Tech_config_*.o $O/Tech_tagfile_*.o \
//       $O/Tech_dstruct_hash.c.o $O/Platform_msvc_qsort.c.o $O/Platform_win32_file.c.o \
//       $O/Platform_thief_trace.c.o $O/Platform_win32_ini.c.o $O/Platform_win32_mapping.c.o \
//       -o property_test
//   THIEF_ROOT="$THIEF_INSTALL_DIR" ./property_test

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
#include "propstor.h"
#include "tagfile.h"
#include "thief_platform.h"
#include "traitman.h"

HRESULT PropertyManagerCreate();

extern "C" void ThiefLog(const char *, ...) {}
extern "C" void ThiefLogAlways(const char *, ...) {}

static int s_nFailures;
static int s_nCritical;
static std::string s_Log;

extern "C" void CriticalMsg(const char *text, const char *, int)
{
    ++s_nCritical;
    s_Log += "critical ";
    (void)text;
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

class cFakeLinkMan : public ILinkManager {
public:
    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return s_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return s_pOuter->AddRef(); }
    virtual ULONG Release() { return s_pOuter->Release(); }
    virtual IRelation *GetRelation(RelationID) { return NULL; }
    virtual IRelation *GetRelationNamed(const char *) { return NULL; }
    virtual HRESULT Notify(eRelationNotifyMsg, RelationNotifyData) { return S_OK; }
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
};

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

static cFakeLinkMan s_LinkMan;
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

static void PropListener(sPropertyListenMsg *msg, PropListenerData data)
{
    Log("%s%x:%d=%d", (const char *)data, msg->type, msg->obj, msg->value.intval);
}

static sPropertyDesc Desc(const char *name, ulong flags, const sPropertyConstraint *constraints = NULL)
{
    sPropertyDesc desc;

    memset(&desc, 0, sizeof(desc));
    strncpy(desc.name, name, sizeof(desc.name) - 1);
    desc.flags = flags;
    desc.constraints = constraints;
    return desc;
}

// The property manager: IDs from 1 in creation order, the null property
// for unknown names, Notify in the required order.
static void TestManager(IPropertyManager *propMan)
{
    static const sPropertyConstraint needsA[] = { { kPropertyRequires, "OrderA" }, { kPropertyNullConstraint, NULL } };
    sPropertyDesc descB = Desc("OrderB", 0, needsA), descA = Desc("OrderA", 0), dup = Desc("OrderA", 0);
    IIntProperty *b, *a, *again;
    IProperty *prop;
    sPropertyIter iter;
    std::string order;
    int beforeA = -1, afterB = -1, i = 0;

    prop = propMan->GetPropertyNamed("Transient");
    CHECK(prop->GetID() == 1);
    prop->Release();
    prop = propMan->GetPropertyNamed("Immobile");
    CHECK(prop->GetID() == 2);
    prop->Release();
    prop = propMan->GetPropertyNamed("NoSuchProperty");
    CHECK(prop->GetID() == PROPID_NULL && prop->Create(1) == E_FAIL && !prop->IsRelevant(1));
    CHECK(strcmp(prop->Describe()->name, "NULL") == 0);
    prop->Release();
    prop = propMan->GetProperty(999);
    CHECK(prop->GetID() == PROPID_NULL);
    prop->Release();

    b = CreateIntProperty(&descB, kPropertyImplHash);
    a = CreateIntProperty(&descA, kPropertyImplHash);
    CHECK(a->GetID() == b->GetID() + 1);
    // A second property of a name is refused (and never released: its
    // destructor would unregister the first, as in 1.37).
    s_Log.clear();
    again = CreateIntProperty(&dup, kPropertyImplHash);
    CHECK(again->GetID() == PROPID_NULL);
    CHECK(Expect("critical "));
    --s_nCritical;
    prop = propMan->GetPropertyNamed("ordera");
    CHECK(prop == a);
    prop->Release();

    propMan->BeginIter(&iter);
    while ((prop = propMan->NextIter(&iter)) != NULL) {
        if (prop == a)
            beforeA = i;
        if (prop == b)
            afterB = i;
        ++i;
        prop->Release();
    }
    CHECK(beforeA >= 0 && afterB == beforeA + 1);
    a->Release();
    b->Release();
}

// Values, inheritance, listeners.
static void TestValues(IObjectSystem *objSys)
{
    sPropertyDesc desc = Desc("TestInt", 0), boolDesc = Desc("TestBits", 0), concDesc = Desc("TestConc", kPropertyConcrete);
    ObjID archetype = objSys->Create(ROOT_ARCHETYPE, kObjectAbstract);
    ObjID obj = objSys->Create(archetype, kObjectConcrete);
    IIntProperty *prop = CreateIntProperty(&desc, kPropertyImplHash);
    IBoolProperty *bits;
    IIntProperty *conc;
    int value = 0;

    CHECK(s_Archetypes[obj] == archetype);
    prop->Listen(kListenPropModify | kListenPropSet | kListenPropUnset, PropListener, (void *)"i");
    s_Log.clear();
    CHECK(prop->Set(archetype, 5) == S_OK);
    CHECK(prop->Get(obj, &value) && value == 5);
    CHECK(!prop->GetSimple(obj, &value));
    CHECK(prop->IsRelevant(obj) && !prop->IsSimplyRelevant(obj));
    CHECK(prop->Set(obj, 7) == S_OK);
    CHECK(prop->Set(obj, 8) == S_FALSE);
    CHECK(prop->Get(obj, &value) && value == 8);
    CHECK(prop->Delete(obj) == S_OK);
    CHECK(prop->Get(obj, &value) && value == 5);
    CHECK(prop->Delete(obj) == S_FALSE);
    CHECK(Expect("i3:-2=5 i3:1=7 i1:1=8 i4:1=8 "));
    // Copy from the archetype: a new value for obj.
    CHECK(prop->Copy(obj, archetype) == S_OK);
    CHECK(prop->GetSimple(obj, &value) && value == 5);
    CHECK(Expect("i3:1=5 "));
    CHECK(prop->Create(obj) == S_FALSE);

    // The bit vector: Get fills in the value and still says FALSE; Delete
    // finds nothing to delete (1.37).
    bits = CreateBoolProperty(&boolDesc, kPropertyImplBoolean);
    CHECK(bits->Set(obj, TRUE) == S_OK);
    value = FALSE;
    CHECK(!bits->GetSimple(obj, &value) && value == TRUE);
    CHECK(bits->IsSimplyRelevant(obj));
    CHECK(bits->Delete(obj) == S_FALSE && bits->IsSimplyRelevant(obj));
    CHECK(strcmp(bits->DescribeType()->type, "BOOL") == 0);

    // The object system's transience (sparse hash).
    CHECK(!objSys->ObjIsTransient(obj));
    objSys->SetObjTransience(obj, TRUE);
    CHECK(objSys->ObjIsTransient(obj));
    objSys->SetObjTransience(obj, FALSE);
    CHECK(!objSys->ObjIsTransient(obj));

    // Concrete only: the archetype's value in the abstract part.
    conc = CreateIntProperty(&concDesc, kPropertyImplBigArray);
    CHECK(conc->Set(archetype, 3) == S_OK && conc->Set(obj, 4) == S_OK);
    CHECK(conc->GetSimple(archetype, &value) && value == 3);
    CHECK(conc->GetSimple(obj, &value) && value == 4);
    CHECK(conc->Delete(obj) == S_OK && conc->Get(obj, &value) && value == 3);

    // Deleting the object deletes its values.
    CHECK(prop->IsSimplyRelevant(obj));
    objSys->Destroy(obj);
    CHECK(!prop->IsSimplyRelevant(obj));
    objSys->Destroy(archetype);
    CHECK(!prop->IsSimplyRelevant(archetype));
    prop->Release();
    bits->Release();
    conc->Release();
}

// Unique, caseless names.
static void TestNames(IObjectSystem *objSys, IInvStringProperty *symName)
{
    ObjID a = objSys->Create(ROOT_ARCHETYPE, kObjectConcrete);
    ObjID b = objSys->Create(ROOT_ARCHETYPE, kObjectConcrete);
    char unique[32];
    const char *name;
    ObjID found;

    IStringProperty *asString;
    IPropertyStore *store;

    CHECK(symName->QueryInterface(&IID_IStringProperty, (void **)&asString) == S_OK);
    CHECK(asString->GetID() == symName->GetID());
    asString->Release();
    CHECK(symName->QueryInterface(&IID_IPropertyStore, (void **)&store) == S_OK);
    CHECK(store->Relevant(OBJ_NULL) == FALSE);
    store->Release();
    objSys->NameObject(a, "Lamp");
    CHECK(objSys->GetObjectNamed("lamp") == a);
    objSys->NameObject(b, "LAMP");
    sprintf(unique, "Object#%d", b);
    CHECK(symName->GetSimple(b, &name) && strcmp(name, unique) == 0);
    CHECK(symName->GetObj(unique, &found) && found == b);
    objSys->NameObject(a, "Torch");
    CHECK(!symName->GetObj("Lamp", &found));
    CHECK(objSys->GetObjectNamed("TORCH") == a);
    objSys->Destroy(a);
    CHECK(!symName->GetObj("Torch", &found));
    objSys->Destroy(b);
}

// Every generic type through a save and a load.
static void TestSaveLoad(IObjectSystem *objSys)
{
    sPropertyDesc fd = Desc("TestFloat", 0), ld = Desc("TestLabel", 0), vd = Desc("TestVector", 0);
    sPropertyDesc sd = Desc("TestString", 0), td = Desc("TestTrans", kPropertyTransient);
    IFloatProperty *f = CreateFloatProperty(&fd, kPropertyImplHash);
    ILabelProperty *l = CreateLabelProperty(&ld, kPropertyImplLlist);
    IVectorProperty *v = CreateVectorProperty(&vd, kPropertyImplSparseHash);
    IStringProperty *s = CreateStringProperty(&sd, kPropertyImplHash);
    IIntProperty *t = CreateIntProperty(&td, kPropertyImplHash);
    ObjID archetype = objSys->Create(ROOT_ARCHETYPE, kObjectAbstract);
    ObjID obj = objSys->Create(archetype, kObjectConcrete);
    Label label, *pLabel;
    mxs_vector vec = { 1.5f, -2.0f, 1e6f }, *pVec;
    float fvalue;
    const char *text;
    int ivalue;
    cMemTagFile file;
    const std::vector<uchar> *block;

    memset(&label, 0, sizeof(label));
    strcpy(label.text, "candle");
    f->Set(obj, 0.25f);
    l->Set(archetype, &label);
    v->Set(obj, &vec);
    s->Set(obj, "a longer text");
    s->Set(archetype, "short");
    t->Set(obj, 9);
    CHECK(f->Get(obj, &fvalue) && fvalue == 0.25f);
    CHECK(l->Get(obj, &pLabel) && strcmp(pLabel->text, "candle") == 0);

    CHECK(objSys->DatabaseNotify(kObjNotifySave | kObjParts, &file) == S_OK);
    CHECK(file.m_Blocks.count("P$TestTrans") == 0);
    CHECK(file.m_Blocks.count("P$TestFloat") == 1);
    CHECK(file.m_Versions["P$TestFloat"].major == 2 && file.m_Versions["P$TestFloat"].minor == 4);
    // The names are cut to 9 characters.
    CHECK(file.m_Versions["P$TestLabel"].minor == 16 && file.m_Versions["P$TestVecto"].minor == 12);
    CHECK(file.m_Versions["P$TestStrin"].minor == 0x11);
    // Little-endian on disk: obj, size, data.
    block = &file.m_Blocks["P$TestFloat"];
    CHECK(block->size() == 12 && ThiefReadLE32(&(*block)[0]) == (uint)obj && ThiefReadLE32(&(*block)[4]) == 4);
    CHECK(ThiefReadLE32(&(*block)[8]) == 0x3E800000);
    block = &file.m_Blocks["P$TestStrin"];
    CHECK(block->size() == 2 * 8 + 4 + 14 + 4 + 6);

    objSys->Reset();
    CHECK(!f->IsSimplyRelevant(obj) && !s->IsSimplyRelevant(archetype));
    file.m_bWriting = FALSE;
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjParts, &file) == S_OK);
    s_Archetypes[obj] = archetype;
    CHECK(f->GetSimple(obj, &fvalue) && fvalue == 0.25f);
    CHECK(l->Get(obj, &pLabel) && strcmp(pLabel->text, "candle") == 0);
    CHECK(v->GetSimple(obj, &pVec) && pVec->x == 1.5f && pVec->y == -2.0f && pVec->z == 1e6f);
    CHECK(s->GetSimple(obj, &text) && strcmp(text, "a longer text") == 0);
    CHECK(s->GetSimple(archetype, &text) && strcmp(text, "short") == 0);
    CHECK(!t->Get(obj, &ivalue));

    f->Release();
    l->Release();
    v->Release();
    s->Release();
    t->Release();
}

// The values of a P$ block: (object, size) pairs.
static int CountRecords(const char *path, const char *name, ulong *version)
{
    ITagFile *file = TagFileOpen(path, kTagOpenRead);
    TagFileTag tag;
    TagVersion found = { 2, 0x7FFFFFFF };
    uchar header[8];
    int count = 0;

    if (file == NULL)
        return -1;
    memset(&tag, 0, sizeof(tag));
    sprintf(tag.label, "P$%.9s", name);
    if (file->OpenBlock(&tag, &found) >= 0) {
        while (file->TellFromEnd() > 0) {
            file->Read((char *)header, 8);
            file->Seek(file->Tell() + ThiefReadLE32(header + 4), kTagSeekFromStart);
            ++count;
        }
        file->CloseBlock();
        *version = found.minor;
    }
    file->Release();
    return count;
}

static int CountValues(IProperty *prop)
{
    sPropertyObjIter iter;
    ObjID obj;
    int count = 0;

    prop->IterStart(&iter);
    while (prop->IterNext(&iter, &obj))
        ++count;
    prop->IterStop(&iter);
    return count;
}

// The files are opened below THIEF_ROOT (the installation). The
// descriptions are 1.37's (flags), the stores the port's choice.
static void TestGameData(IObjectSystem *objSys, IInvStringProperty *symName)
{
    sPropertyDesc hd = Desc("HitPoints", 0), md = Desc("ModelName", 0), sd = Desc("Scale", 0x11);
    IIntProperty *hit = CreateIntProperty(&hd, kPropertyImplHash);
    ILabelProperty *model = CreateLabelProperty(&md, kPropertyImplHash);
    IVectorProperty *scale = CreateVectorProperty(&sd, kPropertyImplSparseHash);
    IProperty *props[] = { symName, hit, model, scale };
    const char *names[] = { "SymName", "HitPoints", "ModelName", "Scale" };
    int expected[4] = { 0, 0, 0, 0 }, counts[4], i, named = 0, unique = 0;
    sPropertyObjIter iter;
    const char *name;
    ObjID obj, found;
    ulong version;
    ITagFile *file;

    for (i = 0; i < 4; ++i) {
        expected[i] = CountRecords("dark.gam", names[i], &version);
        expected[i] += CountRecords("miss1.mis", names[i], &version);
    }
    if (expected[0] < 0) {
        printf("  (no dark.gam: game data part skipped)\n");
        goto done;
    }
    objSys->Reset();
    file = TagFileOpen("dark.gam", kTagOpenRead);
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjPartAbstract, file) == S_OK);
    file->Release();
    file = TagFileOpen("miss1.mis", kTagOpenRead);
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjPartConcrete, file) == S_OK);
    file->Release();
    CHECK(objSys->DatabaseNotify(kObjNotifyPostLoad | kObjParts, NULL) == S_OK);
    for (i = 0; i < 4; ++i) {
        counts[i] = CountValues(props[i]);
        printf("  %-9s %5d values (blocks: %d)\n", names[i], counts[i], expected[i]);
        CHECK(counts[i] == expected[i] && counts[i] > 0);
    }
    // Every name finds its object (names are unique in the files).
    symName->IterStart(&iter);
    while (symName->IterNextValue(&iter, &obj, &name)) {
        ++named;
        if (symName->GetObj(name, &found) && found == obj)
            ++unique;
    }
    symName->IterStop(&iter);
    CHECK(named == unique);
done:
    hit->Release();
    model->Release();
    scale->Release();
}

int main()
{
    static const sPropertyDesc symDesc = { "SymName", 0xC1 };
    IAggregate *aggregate;
    IObjectSystem *objSys;
    IPropertyManager *propMan;
    IInvStringProperty *symName;

    config_init();
    config_set_int("obj_min", -6143);
    config_set_int("obj_max", 2041);

    CHECK(AppAggregateCreate(&IID_IAggregate) == S_OK);
    aggregate = AppGetObj(IAggregate);
    s_pOuter = aggregate;
    CHECK(PropertyManagerCreate() == S_OK);
    CHECK(ObjectSystemCreate() == S_OK);
    AddFake(aggregate, &IID_ILinkManager, "IID_ILinkManager", &s_LinkMan);
    AddFake(aggregate, &IID_ITraitManager, "IID_ITraitManager", &s_TraitMan);
    aggregate->Init();
    aggregate->Release();
    objSys = AppGetObj(IObjectSystem);
    propMan = AppGetObj(IPropertyManager);
    CHECK(objSys != NULL && propMan != NULL);
    symName = CreateInvStringProperty(&symDesc, kPropertyImplHash);
    objSys->Reset();
    objSys->DatabaseNotify(kObjNotifyDefault, NULL);

    TestManager(propMan);
    TestValues(objSys);
    TestNames(objSys, symName);
    TestSaveLoad(objSys);
    if (getenv("THIEF_ROOT") != NULL)
        TestGameData(objSys, symName);

    symName->Release();
    propMan->Release();
    objSys->Release();
    printf("%s: %d failure(s), %d CriticalMsg(s)\n", s_nFailures == 0 ? "PASS" : "FAIL", s_nFailures, s_nCritical);
    AppOnExit();
    return s_nFailures != 0;
}
