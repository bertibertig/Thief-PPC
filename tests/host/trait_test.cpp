// Thief PPC host test: the trait system (Dark/traitman.cpp, traitq.cpp,
// trait.cpp, trcache.cpp, donorq.cpp, traisrch.cpp, traitlnk.cpp,
// traitprp.cpp) against the behaviour read from Dromed.exe 1.37, with the
// real object system, property manager, link manager, trait manager and
// donor cache in the aggregate: the root and MetaProperty archetypes,
// archetype chains, metaproperties and their special priorities, the
// queries of every type, inherited property values through the cached
// and the uncached trait, the cache and its flushes, hierarchy listener
// messages, and the donors of every object of dark.gam and miss1.mis
// against a plain depth-first search over the MetaProp links.
//
//   tools/host_run.sh --build-only
//   O=.host-out/obj
//   g++ -m32 -g -std=gnu++98 -iquote retro68/Dark -iquote retro68/Tech/comtools \
//       -iquote retro68/Tech/cpptools -iquote retro68/Tech/lg -iquote retro68/Tech/appcore \
//       -iquote retro68/Tech/config -iquote retro68/Tech/tagfile -iquote retro68/Platform \
//       -idirafter retro68/Platform/win32-include tests/host/trait_test.cpp \
//       $O/Dark_objsys.cpp.o $O/Dark_objquery.cpp.o $O/Dark_objremap.cpp.o \
//       $O/Dark_propguid.cpp.o $O/Dark_dataops.cpp.o $O/Dark_nameprop.cpp.o \
//       $O/Dark_property.cpp.o $O/Dark_propface.cpp.o $O/Dark_propman.cpp.o \
//       $O/Dark_propmix.cpp.o $O/Dark_propnull.cpp.o $O/Dark_propsave.cpp.o \
//       $O/Dark_propstor.cpp.o $O/Dark_strprop.cpp.o $O/Dark_link*.o $O/Dark_lnk*.o \
//       $O/Dark_querynul.cpp.o $O/Dark_rel*.o $O/Dark_trai*.o $O/Dark_trcache.cpp.o \
//       $O/Dark_donorq.cpp.o $O/Tech_comtools_*.o $O/Tech_cpptools_*.o \
//       $O/Tech_lg_appagg.cpp.o $O/Tech_lg_hashfns.cpp.o $O/Tech_lg_lglog.cpp.o \
//       $O/Tech_appcore_appcore.cpp.o $O/Tech_config_*.o $O/Tech_tagfile_*.o \
//       $O/Tech_dstruct_hash.c.o $O/Platform_msvc_qsort.c.o $O/Platform_win32_file.c.o \
//       $O/Platform_thief_trace.c.o $O/Platform_win32_ini.c.o $O/Platform_win32_mapping.c.o \
//       -o trait_test
//   THIEF_ROOT="$THIEF_INSTALL_DIR" ./trait_test

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "appagg.h"
#include "appcore.h"
#include "config.h"
#include "iobjsys.h"
#include "linkman.h"
#include "lnkquery.h"
#include "netprops.h"
#include "osysbase.h"
#include "playrobj.h"
#include "propface.h"
#include "propman.h"
#include "relation.h"
#include "tagfile.h"
#include "thief_platform.h"
#include "traitlnk.h"
#include "traitman.h"
#include "trcache.h"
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

#define CHECK_STR(actual, expected)                                                          \
    do {                                                                                     \
        std::string a_ = (actual), e_ = (expected);                                          \
        if (a_ != e_) {                                                                      \
            printf("  FAILED %s:%d: %s\n    got:      %s\n    expected: %s\n", __FILE__, __LINE__, \
                   #actual, a_.c_str(), e_.c_str());                                         \
            ++s_nFailures;                                                                   \
        }                                                                                    \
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

static sPropertyDesc Desc(const char *name, ulong flags)
{
    sPropertyDesc desc;

    memset(&desc, 0, sizeof(desc));
    strncpy(desc.name, name, sizeof(desc.name));
    desc.flags = flags;
    return desc;
}

// The objects of a query, in order.
static std::string Objs(IObjectQuery *query)
{
    std::string out;
    char buffer[16];

    for (; !query->Done(); query->Next()) {
        snprintf(buffer, sizeof(buffer), "%s%d", out.empty() ? "" : " ", query->Object());
        out += buffer;
    }
    query->Release();
    return out;
}

static std::string Donors(ITraitManager *traitMan, ObjID obj, eTraitQueryType type)
{
    return Objs(traitMan->Query(obj, type));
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

static void HierarchyListener(const sHierarchyMsg *msg, void *)
{
    Log("%s:%d<-%d", msg->kind == kDonorAdded ? "add" : "rem", msg->obj, msg->donor);
}

static std::string Priorities(ITraitManager *traitMan, ObjID obj)
{
    IObjectQuery *query = traitMan->Query(obj, kTraitQueryDonors);
    IDonorQuery *donors;
    std::string out;

    CHECK(query->QueryInterface(&IID_IDonorQuery, (void **)&donors) == S_OK);
    for (; !donors->Done(); donors->Next())
        out += Fmt("%s%d:%d", out.empty() ? "" : " ", donors->Object(), donors->Priority());
    donors->Release();
    query->Release();
    return out;
}

static void TestRoot(ITraitManager *traitMan, IObjectSystem *objSys, IInvStringProperty *symName)
{
    ObjID meta = traitMan->RootMetaProperty(), obj;
    const char *name = NULL;

    printf("root archetypes\n");
    CHECK(traitMan->IsArchetype(ROOT_ARCHETYPE));
    CHECK(!traitMan->IsMetaProperty(ROOT_ARCHETYPE));
    CHECK(traitMan->ObjIsDonor(ROOT_ARCHETYPE));
    CHECK(symName->Get(ROOT_ARCHETYPE, &name) && strcmp(name, "Object") == 0);
    CHECK(meta < ROOT_ARCHETYPE && objSys->Exists(meta));
    CHECK(traitMan->IsMetaProperty(meta) && !traitMan->IsArchetype(meta));
    CHECK(symName->GetObj("MetaProperty", &obj) && obj == meta);
    CHECK(traitMan->GetArchetype(meta) == OBJ_NULL);
    CHECK(traitMan->GetArchetype(ROOT_ARCHETYPE) == OBJ_NULL);
    // A second default keeps the MetaProperty archetype.
    objSys->DatabaseNotify(kObjNotifyDefault, NULL);
    CHECK(traitMan->RootMetaProperty() == meta);
    CHECK(traitMan->CreateBaseArchetype("MetaProperty", &obj) == S_FALSE && obj == meta);
}

static void TestHierarchy(ITraitManager *traitMan, IObjectSystem *objSys, IDonorCache *cache)
{
    ObjID a, b, c, m1, m2, m3, o, root = traitMan->RootMetaProperty();
    sDonorCacheStats before, after;

    printf("archetypes, metaproperties, queries\n");
    a = traitMan->CreateArchetype("A", ROOT_ARCHETYPE);
    b = traitMan->CreateArchetype("B", a);
    c = traitMan->CreateConcreteArchetype("C", b);
    CHECK(a < 0 && b < 0 && c > 0);
    CHECK(traitMan->CreateArchetype("A", ROOT_ARCHETYPE) == OBJ_NULL);
    CHECK(traitMan->IsArchetype(a) && traitMan->IsArchetype(c) && traitMan->ObjIsDonor(c));
    CHECK(traitMan->GetArchetype(b) == a && traitMan->GetArchetype(a) == ROOT_ARCHETYPE);
    o = objSys->Create(b, kObjectConcrete);
    CHECK(o > 0 && traitMan->GetArchetype(o) == b && !traitMan->ObjIsDonor(o));
    CHECK_STR(Donors(traitMan, o, kTraitQueryAllArchetypes), Fmt("%d %d -1", b, a));
    CHECK_STR(Donors(traitMan, o, kTraitQueryArchetype), Fmt("%d", b));
    CHECK_STR(Donors(traitMan, o, kTraitQueryAllDonors), Fmt("%d %d %d -1", o, b, a));
    CHECK_STR(Donors(traitMan, a, kTraitQueryDescendents), Fmt("%d", b));
    CHECK_STR(Donors(traitMan, a, kTraitQueryAllDescendents), Fmt("%d %d %d", b, c, o));
    CHECK_STR(Donors(traitMan, o, kTraitQueryDescendents), "");

    // Metaproperties: highest goes 1024 then +8 above the first; lowest
    // goes below the last positive one; below the archetype mirrors it.
    m1 = traitMan->CreateMetaProperty("M1", root);
    m2 = traitMan->CreateMetaProperty("M2", root);
    m3 = traitMan->CreateMetaProperty("M3", m1);
    CHECK(traitMan->IsMetaProperty(m1) && traitMan->GetArchetype(m3) == m1);
    CHECK(traitMan->CreateMetaProperty("M1", root) == OBJ_NULL);
    CHECK(traitMan->AddObjMetaProperty(o, m1) == S_OK);
    CHECK_STR(Priorities(traitMan, o), Fmt("%d:1024 %d:0", m1, b));
    CHECK(traitMan->AddObjMetaProperty(o, m2) == S_OK);
    CHECK_STR(Priorities(traitMan, o), Fmt("%d:1032 %d:1024 %d:0", m2, m1, b));
    CHECK(traitMan->AddObjMetaPropertyPrioritized(o, m3, kMPropLowestPriority) == S_OK);
    CHECK_STR(Priorities(traitMan, o), Fmt("%d:1032 %d:1024 %d:1015 %d:0", m2, m1, m3, b));
    CHECK(traitMan->AddObjMetaPropertyPrioritized(b, m3, kMPropHighestPriority | kMPropPriorityBelowArchetype) ==
          S_OK);
    CHECK(traitMan->AddObjMetaPropertyPrioritized(b, m2, kMPropLowestPriority | kMPropPriorityBelowArchetype) ==
          S_OK);
    CHECK(traitMan->AddObjMetaPropertyPrioritized(b, m1, kMPropHighestPriority | kMPropPriorityBelowArchetype) ==
          S_OK);
    CHECK_STR(Priorities(traitMan, b), Fmt("%d:0 %d:-1015 %d:-1024 %d:-1032", a, m1, m3, m2));
    CHECK(traitMan->AddObjMetaPropertyPrioritized(o, m1, 5) == S_OK);
    CHECK(traitMan->AddObjMetaProperty(o, o) == E_FAIL);
    CHECK(traitMan->AddObjMetaProperty(m1, m2) == E_FAIL);
    CHECK(traitMan->ObjHasDonorIntrinsically(o, m3) && !traitMan->ObjHasDonorIntrinsically(o, a));
    CHECK(traitMan->ObjHasDonor(o, a) && traitMan->ObjHasDonor(o, root) && !traitMan->ObjHasDonor(b, o));
    // Depth first, nearest first; the root metaproperty has no archetype,
    // and abstract-abstract links (partition 0) come before the others.
    CHECK_STR(Donors(traitMan, o, kTraitQueryAllDonors),
              Fmt("%d %d %d %d %d %d %d %d %d %d %d %d -1 %d %d %d %d %d %d %d", o, m2, root, m1, root, m3, m1, root,
                  m1, root, b, a, m1, root, m3, m1, root, m2, root));
    CHECK_STR(Donors(traitMan, m1, kTraitQueryAllDescendents),
              Fmt("%d %d %d %d %d %d %d %d %d %d", m3, b, c, o, o, b, c, o, o, o));

    // Removal by priority; the cache forgets obj and its heirs.
    CHECK(traitMan->RemoveObjMetaPropertyPrioritized(o, m1, 5) == S_OK);
    CHECK(traitMan->RemoveObjMetaProperty(o, m1) == S_OK);
    CHECK(traitMan->RemoveObjMetaProperty(o, m1) == S_FALSE);
    CHECK(traitMan->RemoveObjMetaPropertyPrioritized(b, m3, kMPropLowestPriority | kMPropPriorityBelowArchetype) ==
          S_OK);
    CHECK(traitMan->RemoveObjMetaPropertyPrioritized(b, m3, kMPropHighestPriority | kMPropPriorityBelowArchetype) ==
          S_FALSE);
    CHECK_STR(Priorities(traitMan, o), Fmt("%d:1032 %d:1015 %d:0", m2, m3, b));
    CHECK_STR(Priorities(traitMan, b), Fmt("%d:0 %d:-1015 %d:-1032", a, m1, m2));
    CHECK(traitMan->RemoveObjMetaProperty(b, m1) == S_FALSE);
    CHECK(traitMan->RemoveObjMetaPropertyPrioritized(b, m1, kMPropHighestPriority | kMPropPriorityBelowArchetype) ==
          S_OK);
    CHECK(traitMan->RemoveObjMetaPropertyPrioritized(b, m2, kMPropHighestPriority | kMPropPriorityBelowArchetype) ==
          S_OK);
    CHECK(traitMan->RemoveObjMetaProperty(o, m2) == S_OK);
    CHECK(traitMan->RemoveObjMetaProperty(o, m3) == S_OK);
    CHECK_STR(Priorities(traitMan, o), Fmt("%d:0", b));

    // Listener messages: one per MetaProp link birth and death.
    s_Log.clear();
    traitMan->Listen(HierarchyListener, NULL);
    traitMan->AddObjMetaProperty(b, m2);
    traitMan->SetArchetype(b, ROOT_ARCHETYPE);
    traitMan->SetArchetype(b, ROOT_ARCHETYPE);
    traitMan->RemoveObjMetaProperty(b, m2);
    CHECK(Expect(Fmt("add:%d<-%d rem:%d<-%d add:%d<--1 rem:%d<-%d ", b, m2, b, a, b, b, m2).c_str()));
    traitMan->SetArchetype(b, a);
    s_Log.clear();

    // Inherited values: from the archetype, a metaproperty above it, the
    // object itself; the uncached trait gives the same.
    {
        sPropertyDesc cd = Desc("Cached", 0), ud = Desc("Uncached", kPropertyNoCache);
        sPropertyDesc nd = Desc("NoInherit", kPropertyNoInherit);
        IIntProperty *cp = CreateIntProperty(&cd, kPropertyImplHash);
        IIntProperty *up = CreateIntProperty(&ud, kPropertyImplHash);
        IIntProperty *np = CreateIntProperty(&nd, kPropertyImplHash);
        IIntProperty *props[2] = { cp, up };
        ObjID d = traitMan->CreateArchetype("D", b);
        ITrait *trait;
        int value, i;

        for (i = 0; i < 2; ++i) {
            IIntProperty *p = props[i];

            p->Set(a, 5);
            CHECK(p->Get(o, &value) && value == 5);
            CHECK(p->Get(d, &value) && value == 5);
            CHECK(p->Get(d, &value) && value == 5);
            CHECK(!p->GetSimple(o, &value));
            traitMan->AddObjMetaProperty(b, m1);
            p->Set(m1, 7);
            CHECK(p->Get(o, &value) && value == 7);
            CHECK(p->Get(d, &value) && value == 7);
            traitMan->RemoveObjMetaProperty(b, m1);
            CHECK(p->Get(o, &value) && value == 5);
            CHECK(p->Get(d, &value) && value == 5);
            p->Set(b, 6);
            CHECK(p->Get(d, &value) && value == 6);
            p->Set(o, 9);
            CHECK(p->Get(o, &value) && value == 9);
            p->Delete(b);
            CHECK(p->Get(d, &value) && value == 5);
            p->Delete(a);
            CHECK(!p->Get(d, &value));
            CHECK(p->QueryInterface(&IID_ITrait, (void **)&trait) == S_OK);
            CHECK(trait->PossessedBy(o) && trait->IntrinsicTo(o) && !trait->PossessedBy(d));
            CHECK(trait->GetDonor(o) == OBJ_NULL);
            p->Set(a, 1);
            CHECK(trait->GetDonor(d) == a && trait->PossessedBy(d) && !trait->IntrinsicTo(d));
            CHECK_STR(Objs(trait->GetAllDonors(o)), Fmt("%d %d", o, a));
            CHECK_STR(Objs(trait->GetAllHeirs(a, kObjectAbstract)), Fmt("%d %d", b, d));
            CHECK_STR(Objs(trait->GetAllHeirs(a, kObjectConcrete)), Fmt("%d %d", c, o));
            CHECK_STR(Objs(trait->GetAllHeirs(a, kObjectAll)), Fmt("%d %d %d %d", b, d, c, o));
            trait->Release();
        }
        np->Set(a, 3);
        CHECK(!np->Get(d, &value) && np->GetSimple(a, &value) && value == 3);
        CHECK(np->QueryInterface(&IID_ITrait, (void **)&trait) == S_OK);
        CHECK(trait->GetDonor(d) == OBJ_NULL && Objs(trait->GetAllDonors(d)) == "");
        CHECK(Objs(trait->GetAllDonors(a)) == Fmt("%d", a) && Objs(trait->GetAllHeirs(a, kObjectAll)) == "");
        trait->Release();

        // The cache answers abstract objects; concrete ones only with
        // kDonorCachePermitConcrete.
        cache->GetTotalStats(&before);
        CHECK(cp->Get(d, &value) && value == 1);
        CHECK(cp->Get(d, &value) && value == 1);
        cache->GetTotalStats(&after);
        CHECK(after.hits > before.hits);
        CHECK(cp->Get(o, &value) && value == 9);
        CHECK(cp->Get(c, &value) && value == 1);
        CHECK(cache->GetByTraitName("Cached", &after) == S_OK && after.adds > 0);
        CHECK(cache->GetByTraitName("Uncached", &after) == S_FALSE);
        CHECK(cache->Flush(FLUSH_ALL_OBJS, FLUSH_ALL_TRAITS) == S_OK);
        CHECK(cp->Get(d, &value) && value == 1);

        objSys->Destroy(d);
        np->Release();
        up->Release();
        cp->Release();
    }
    objSys->Destroy(o);
    CHECK_STR(Donors(traitMan, b, kTraitQueryDescendents), Fmt("%d", c));
}

// The plain search: obj, then depth first its direct donors in priority
// order; the first object that has the trait itself, other than obj.
static void Preorder(ITraitManager *traitMan, ObjID obj, std::vector<ObjID> &out)
{
    IObjectQuery *query = traitMan->Query(obj, kTraitQueryDonors);
    std::vector<ObjID> kids;
    uint i;

    out.push_back(obj);
    for (; !query->Done(); query->Next())
        kids.push_back(query->Object());
    query->Release();
    for (i = 0; i < kids.size(); ++i)
        Preorder(traitMan, kids[i], out);
}

static ObjID RefDonor(ITraitManager *traitMan, IProperty *prop, ObjID obj)
{
    std::vector<ObjID> order;
    uint i;

    Preorder(traitMan, obj, order);
    for (i = 0; i < order.size(); ++i) {
        if (order[i] != obj && prop->IsSimplyRelevant(order[i]))
            return order[i];
    }
    return OBJ_NULL;
}

static int BlockSize(const char *path, const char *tagName)
{
    ITagFile *file = TagFileOpen(path, kTagOpenRead);
    TagFileTag tag;
    TagVersion found = { 2, 0x7FFFFFFF };
    int size = 0;

    if (file == NULL)
        return -1;
    memset(&tag, 0, sizeof(tag));
    strncpy(tag.label, tagName, sizeof(tag.label) - 1);
    if (file->OpenBlock(&tag, &found) >= 0) {
        size = (int)file->TellFromEnd();
        file->CloseBlock();
    }
    file->Release();
    return size;
}

static void TestGameData(ITraitManager *traitMan, IObjectSystem *objSys, IDonorCache *cache)
{
    sPropertyDesc md = Desc("ModelName", 0), hd = Desc("HitPoints", 0);
    ILabelProperty *model = CreateLabelProperty(&md, kPropertyImplHash);
    IIntProperty *hit = CreateIntProperty(&hd, kPropertyImplHash);
    IProperty *props[2] = { model, hit };
    ITrait *traits[2];
    ILinkManager *linkMan = AppGetObj(ILinkManager);
    IRelation *metaProps = linkMan->GetRelationNamed("MetaProp");
    int links = 0, records, donors = 0, archetypes = 0, metas = 0, checked = 0, bad = 0, misorder = 0;
    int pass, i, prev;
    sDonorCacheParams params;
    IObjectQuery *objs, *query;
    IDonorQuery *dq;
    ObjID obj, want, got;
    ITagFile *file;

    printf("game data\n");
    records = BlockSize("dark.gam", "L$MetaProp");
    if (records < 0) {
        printf("  (no dark.gam: game data part skipped)\n");
        goto done;
    }
    records = (records + BlockSize("miss1.mis", "L$MetaProp")) / 14;
    for (i = 0; i < 2; ++i)
        CHECK(props[i]->QueryInterface(&IID_ITrait, (void **)&traits[i]) == S_OK);

    objSys->Reset();
    file = TagFileOpen("dark.gam", kTagOpenRead);
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjPartAbstract, file) == S_OK);
    file->Release();
    CHECK(objSys->DatabaseNotify(kObjNotifyPostLoad | kObjPartAbstract, NULL) == S_OK);
    file = TagFileOpen("miss1.mis", kTagOpenRead);
    CHECK(objSys->DatabaseNotify(kObjNotifyLoad | kObjPartConcrete, file) == S_OK);
    file->Release();
    CHECK(objSys->DatabaseNotify(kObjNotifyPostLoad | kObjPartConcrete, NULL) == S_OK);
    CHECK(objSys->DatabaseNotify(kObjNotifyPostLoad, NULL) == S_OK);

    objs = objSys->Iter(kObjectAll);
    for (; !objs->Done(); objs->Next()) {
        ILinkQuery *lq;

        obj = objs->Object();
        for (lq = metaProps->Query(obj, LINKOBJ_WILDCARD); !lq->Done(); lq->Next())
            ++links;
        lq->Release();
        if (traitMan->ObjIsDonor(obj)) {
            ++donors;
            archetypes += traitMan->IsArchetype(obj);
            metas += traitMan->IsMetaProperty(obj);
        }
        // The direct donors come in falling priority.
        // (Without MetaProp links it is the empty object query.)
        query = traitMan->Query(obj, kTraitQueryDonors);
        if (query->QueryInterface(&IID_IDonorQuery, (void **)&dq) == S_OK) {
            for (prev = 0x7FFFFFFF; !dq->Done(); dq->Next()) {
                if (dq->Priority() > prev)
                    ++misorder;
                prev = dq->Priority();
            }
            dq->Release();
        } else {
            CHECK(query->Done() && GetObjectMetaPropLinks(obj) == NULL);
        }
        query->Release();
    }
    objs->Release();
    printf("  %d MetaProp links (records: %d), %d donors: %d archetypes, %d metaproperties\n", links, records,
           donors, archetypes, metas);
    // One link of dark.gam starts at concrete object 1, which the game
    // system does not have.
    CHECK(links == records - 1);
    CHECK(donors == archetypes + metas && archetypes > 0 && metas > 0);
    CHECK(misorder == 0);
    CHECK(traitMan->IsMetaProperty(traitMan->RootMetaProperty()));

    // Every object's donor of both properties: cold cache, warm cache,
    // and with concrete objects cached too.
    for (pass = 0; pass < 3; ++pass) {
        if (pass == 2) {
            cache->GetParams(&params);
            params.flags |= kDonorCachePermitConcrete;
            cache->SetParams(&params);
        }
        objs = objSys->Iter(kObjectAll);
        for (; !objs->Done(); objs->Next()) {
            obj = objs->Object();
            for (i = 0; i < 2; ++i) {
                want = RefDonor(traitMan, props[i], obj);
                got = traits[i]->GetDonor(obj);
                ++checked;
                if (got != want) {
                    if (bad < 10)
                        printf("  pass %d %s %d: donor %d, expected %d\n", pass, props[i]->Describe()->name, obj,
                               got, want);
                    ++bad;
                }
            }
        }
        objs->Release();
    }
    cache->GetParams(&params);
    params.flags &= ~kDonorCachePermitConcrete;
    cache->SetParams(&params);
    {
        sDonorCacheStats stats;

        cache->GetTotalStats(&stats);
        printf("  %d donor lookups, %d wrong; cache: %lu adds, %lu hits, %lu misses, %lu drops\n", checked, bad,
               stats.adds, stats.hits, stats.misses, stats.drops);
        CHECK(stats.hits > 0);
    }
    CHECK(bad == 0 && checked > 0);
    for (i = 0; i < 2; ++i)
        traits[i]->Release();
    objSys->Reset();
done:
    metaProps->Release();
    linkMan->Release();
    hit->Release();
    model->Release();
}

int main()
{
    IAggregate *aggregate;
    IObjectSystem *objSys;
    ITraitManager *traitMan;
    IDonorCache *cache;
    IPropertyManager *propMan;
    IInvStringProperty *symName;
    IProperty *prop;

    setvbuf(stdout, NULL, _IONBF, 0);
    config_init();
    config_set_int("obj_min", -6143);
    config_set_int("obj_max", 2041);

    CHECK(AppAggregateCreate(&IID_IAggregate) == S_OK);
    aggregate = AppGetObj(IAggregate);
    CHECK(PropertyManagerCreate() == S_OK);
    CHECK(LinkManagerCreate() == S_OK);
    CHECK(ObjectSystemCreate() == S_OK);
    DonorCacheCreate();
    CHECK(TraitManagerCreate() == S_OK);
    aggregate->Init();
    aggregate->Release();
    objSys = AppGetObj(IObjectSystem);
    traitMan = AppGetObj(ITraitManager);
    cache = AppGetObj(IDonorCache);
    propMan = AppGetObj(IPropertyManager);
    CHECK(objSys != NULL && traitMan != NULL && cache != NULL && propMan != NULL);
    prop = propMan->GetPropertyNamed("SymName");
    CHECK(prop != NULL && prop->QueryInterface(&IID_IInvStringProperty, (void **)&symName) == S_OK);
    SafeRelease(prop);
    CHECK(gMetaPropRelID > 0);
    objSys->Reset();
    objSys->DatabaseNotify(kObjNotifyDefault, NULL);

    TestRoot(traitMan, objSys, symName);
    TestHierarchy(traitMan, objSys, cache);
    if (getenv("THIEF_ROOT") != NULL)
        TestGameData(traitMan, objSys, cache);

    symName->Release();
    propMan->Release();
    cache->Release();
    traitMan->Release();
    objSys->Release();
    printf("%s: %d failure(s), %d CriticalMsg(s)\n", s_nFailures == 0 ? "PASS" : "FAIL", s_nFailures, s_nCritical);
    AppOnExit();
    return s_nFailures != 0;
}
