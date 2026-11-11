// Thief PPC host test: the stand-in registration of the game files'
// properties and relations (Dark/UnportedProps.cpp) with the real
// database stack (object system, property and link managers, traits,
// dbfile). For dark.gam and each of the 17 missions, dbLoad loads them as
// the game does; then every P$ entry, L$ record and LD$ record of the two
// files is checked against what the property and link managers hold:
//   - every block of the files belongs to a registered property or
//     relation (Firer's linked property is left out);
//   - every entry of a block property is as big as the property's block;
//   - every value that loaded equals the file's bytes (int, bool, float,
//     label, vector, string, block);
//   - every link whose ends loaded is there, with its data.
// Then the objects of the stand-in reader (UnportedObjects.cpp) get the
// same position, model, scale, render type, self-illumination and extra
// light through the properties and their donors.
//
//   tools/host_run.sh --build-only
//   O=.host-out/obj
//   g++ -m32 -g -fsanitize=address -std=gnu++98 -iquote retro68/Dark -iquote retro68/Tech/comtools \
//       -iquote retro68/Tech/cpptools -iquote retro68/Tech/lg -iquote retro68/Tech/appcore \
//       -iquote retro68/Tech/config -iquote retro68/Tech/tagfile -iquote retro68/Tech/darkloop \
//       -iquote retro68/Tech/lgalloc -iquote retro68/Platform -idirafter retro68/Platform/win32-include \
//       tests/host/props_test.cpp \
//       $O/Dark_objsys.cpp.o $O/Dark_objquery.cpp.o $O/Dark_objremap.cpp.o \
//       $O/Dark_propguid.cpp.o $O/Dark_dataops.cpp.o $O/Dark_nameprop.cpp.o \
//       $O/Dark_property.cpp.o $O/Dark_propface.cpp.o $O/Dark_propman.cpp.o \
//       $O/Dark_propmix.cpp.o $O/Dark_propnull.cpp.o $O/Dark_propsave.cpp.o \
//       $O/Dark_propstor.cpp.o $O/Dark_strprop.cpp.o $O/Dark_link*.o $O/Dark_lnk*.o \
//       $O/Dark_querynul.cpp.o $O/Dark_rel*.o $O/Dark_trai*.o $O/Dark_trcache.cpp.o \
//       $O/Dark_donorq.cpp.o $O/Dark_dbfile.cpp.o $O/Dark_filevar.cpp.o $O/Dark_quest.cpp.o \
//       $O/Dark_questprp.cpp.o $O/Dark_quesloop.cpp.o $O/Dark_drkdiff.cpp.o \
//       $O/Dark_dispatch.cpp.o $O/Dark_cfgtool.c.o $O/Dark_UnportedProps.cpp.o \
//       $O/Dark_UnportedObjects.cpp.o $O/Tech_timer_tmwin32.c.o $O/Tech_darkloop_*.o \
//       $O/Tech_comtools_*.o $O/Tech_cpptools_*.o $O/Tech_lg_appagg.cpp.o \
//       $O/Tech_lg_hashfns.cpp.o $O/Tech_lg_lglog.cpp.o $O/Tech_lg_datapath.cpp.o \
//       $O/Tech_appcore_appcore.cpp.o $O/Tech_config_*.o $O/Tech_tagfile_*.o \
//       $O/Tech_dstruct_hash.c.o $O/Platform_msvc_qsort.c.o $O/Platform_win32_file.c.o \
//       $O/Platform_thief_trace.c.o $O/Platform_win32_ini.c.o $O/Platform_win32_mapping.c.o \
//       -o props_test
//   cd "$THIEF_INSTALL_DIR" && THIEF_ROOT=$PWD ./props_test

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "appagg.h"
#include "appcore.h"
#include "config.h"
#include "dbasemsg.h"
#include "dbfile.h"
#include "dispatch.h"
#include "drkdiff.h"
#include "filevar.h"
#include "iobjsys.h"
#include "linkman.h"
#include "lnkquery.h"
#include "loopapi.h"
#include "osysbase.h"
#include "propface.h"
#include "propman.h"
#include "quesloop.h"
#include "questprp.h"
#include "questapi.h"
#include "relation.h"
#include "tagfile.h"
#include "thief_platform.h"
#include "traitman.h"
#include "trcache.h"
#include "UnportedObjects.h"
#include "UnportedProps.h"
#include "UnportedSim.h"

HRESULT PropertyManagerCreate();

extern "C" DWORD timeGetTime(void)
{
    return 0;
}
extern "C" void ThiefLog(const char *, ...) {}
extern "C" void ThiefLogAlways(const char *, ...) {}

static int s_nFailures;
static int s_nCritical;

extern "C" void CriticalMsg(const char *text, const char *, int)
{
    if (++s_nCritical <= 10)
        printf("  CriticalMsg: %s\n", text);
}

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
            ++s_nFailures;                                                   \
        }                                                                    \
    } while (0)

// UnportedSim.h and questapi.h: nothing to see in this test.
void StandInSendScriptMsg(ObjID, const char *) {}
void StandInSendDifficultyMsg(ObjID, int) {}
void StandInObjSetSelfLocked(ObjID, int) {}
void StandInDoorSlam(ObjID, int) {}
void StandInDestroyContents(IObjectSystem *, ObjID) {}
void QuestSendChangeMsg(ObjID, const char *, int, int) {}

// The object system's loop client (as in dbfile_test.cpp): database
// messages to IObjectSystem::DatabaseNotify.
DEFINE_LG_GUID(LOOPID_TestObjSys, 0x7F0);
DEFINE_LG_GUID(LOOPMODE_TestBase, 0x7F1);

static eLoopMessageResult ObjSysReceive(void *, eLoopMessage message, tLoopMessageData data)
{
    const sDatabaseMsg *msg = (const sDatabaseMsg *)data;
    IObjectSystem *objSys;

    if (message == kMsgDatabase) {
        objSys = AppGetObj(IObjectSystem);
        objSys->DatabaseNotify(msg->msg | kObjNotifyDatabase, msg->file);
        objSys->Release();
    }
    return kLoopDispatchContinue;
}

static ILoopClient *MakeObjSysClient(const sLoopClientDesc *desc, tLoopClientData)
{
    return CreateSimpleLoopClient(ObjSysReceive, NULL, desc);
}

static sLoopClientDesc s_ObjSysDesc = { &LOOPID_TestObjSys, "Object system client", 0x4000, kMsgDatabase,
                                        kLCF_Callback, { MakeObjSysClient } };

static void SetupLoop()
{
    static tLoopClientID *kBase[] = { &LOOPID_TestObjSys, &LOOPID_FileVar, &LOOPID_Quest };
    static const sLoopClientDesc *kDescs[] = { &s_ObjSysDesc, &FileVarClientDesc, &QuestDataLoopClientDesc, NULL };
    ILoopManager *manager = AppGetObj(ILoopManager);
    ILoopClientFactory *factory = CreateLoopFactory(kDescs);
    tLoopClientCookie cookie;
    sLoopModeDesc desc;

    CHECK(manager->AddClientFactory(factory, &cookie) == S_OK);
    factory->Release();
    memset(&desc, 0, sizeof(desc));
    desc.name.pID = &LOOPMODE_TestBase;
    strcpy(desc.name.szName, "Base");
    desc.ppClientIDs = kBase;
    desc.nClients = 3;
    CHECK(manager->AddMode(&desc) == S_OK);
    CHECK(manager->SetBaseMode(&LOOPMODE_TestBase) == S_OK);
    manager->Release();
    DispatchInit();
}

static ulong LE32(const uchar *p)
{
    return (ulong)p[0] | (ulong)p[1] << 8 | (ulong)p[2] << 16 | (ulong)p[3] << 24;
}

static float LEFloat(const uchar *p)
{
    ulong u = LE32(p);
    float f;

    memcpy(&f, &u, 4);
    return f;
}

static std::string ReadBlock(ITagFile *file, const TagFileTag *tag)
{
    TagVersion version = { 0x7FFF, 0x7FFF };
    std::string data;
    long size;

    if (file->OpenBlock(tag, &version) < 0)
        return data;
    size = (long)file->TellFromEnd();
    data.resize(size);
    if (size > 0)
        file->Read(&data[0], size);
    file->CloseBlock();
    return data;
}

static std::vector<std::string> BlockNames(ITagFile *file)
{
    std::vector<std::string> names;
    ITagFileIter *iter = file->Iterate();

    for (iter->Start(); !iter->Done(); iter->Next())
        names.push_back(std::string(iter->Tag()->label, strnlen(iter->Tag()->label, sizeof(iter->Tag()->label))));
    delete iter;
    return names;
}

// The registered properties and relations by their tags.
struct sTags {
    std::map<std::string, IProperty *> props;
    std::map<std::string, IRelation *> links, data;
};

static void Tag(std::string &out, const char *prefix, const char *name)
{
    out = prefix;
    out += name;
    if (out.size() > 11)
        out.resize(11);
}

static void CollectTags(sTags *tags)
{
    IPropertyManager *propMan = AppGetObj(IPropertyManager);
    ILinkManager *linkMan = AppGetObj(ILinkManager);
    sPropertyIter piter;
    sRelationIter riter;
    RelationID id;
    IProperty *prop;
    IRelation *rel;
    std::string tag;

    propMan->BeginIter(&piter);
    while ((prop = propMan->NextIter(&piter)) != NULL) {
        Tag(tag, "P$", prop->Describe()->name);
        tags->props[tag] = prop;
        prop->Release();
    }
    linkMan->IterStart(&riter);
    while (linkMan->IterNext(&riter, &id)) {
        if (id <= 0)
            continue;
        rel = linkMan->GetRelation(id);
        Tag(tag, "L$", rel->Describe()->name);
        tags->links[tag] = rel;
        Tag(tag, "LD$", rel->Describe()->name);
        tags->data[tag] = rel;
        rel->Release();
    }
    linkMan->IterStop(&riter);
    linkMan->Release();
    propMan->Release();
}

// Statistics over all files.
static int s_nValues, s_nValuesMissing, s_nValuesDiffer, s_nSizeWrong, s_nLinks, s_nLinksMissing, s_nData,
    s_nDataDiffer;
static std::map<std::string, int> s_Problems;
static int s_nStandInInherited;

static void Problem(const std::string &what)
{
    if (s_Problems[what]++ == 0 && s_Problems.size() <= 40)
        printf("  %s\n", what.c_str());
}

// Compares one value of a property with the file's bytes.
static int SameValue(IProperty *prop, ObjID obj, const uchar *data, ulong size)
{
    IUnportedBlockProperty *block;
    IIntProperty *ints;
    IBoolProperty *bools;
    IFloatProperty *floats;
    ILabelProperty *labels;
    IVectorProperty *vectors;
    IStringProperty *strings;
    IQuestVarProperty *qvars;
    int same = -1;

    if (prop->QueryInterface(&IID_IUnportedBlockProperty, (void **)&block) == S_OK) {
        void *value = NULL;
        const sPropertyTypeDesc *type = NULL;

        (void)type;
        same = block->GetSimple(obj, &value) && memcmp(value, data, size) == 0;
        block->Release();
    } else if (prop->QueryInterface(&IID_IIntProperty, (void **)&ints) == S_OK) {
        int value = 0;

        same = size == 4 && ints->GetSimple(obj, &value) && (ulong)value == LE32(data);
        ints->Release();
    } else if (prop->QueryInterface(&IID_IQuestVarProperty, (void **)&qvars) == S_OK) {
        int value = 0;

        same = size == 4 && qvars->GetSimple(obj, &value) && (ulong)value == LE32(data);
        qvars->Release();
    } else if (prop->QueryInterface(&IID_IBoolProperty, (void **)&bools) == S_OK) {
        int value = 0;

        same = size == 4 && bools->GetSimple(obj, &value) && (value != 0) == (LE32(data) != 0);
        bools->Release();
    } else if (prop->QueryInterface(&IID_IFloatProperty, (void **)&floats) == S_OK) {
        float value = 0;

        same = size == 4 && floats->GetSimple(obj, &value) && memcmp(&value, data, 4) == 0;
        floats->Release();
    } else if (prop->QueryInterface(&IID_ILabelProperty, (void **)&labels) == S_OK) {
        Label *value = NULL;

        same = labels->GetSimple(obj, &value) && memcmp(value->text, data, size < 16 ? size : 16) == 0;
        labels->Release();
    } else if (prop->QueryInterface(&IID_IVectorProperty, (void **)&vectors) == S_OK) {
        mxs_vector *value = NULL;

        same = size == 12 && vectors->GetSimple(obj, &value) && memcmp(value, data, 12) == 0;
        vectors->Release();
    } else if (prop->QueryInterface(&IID_IStringProperty, (void **)&strings) == S_OK) {
        const char *value = NULL;
        std::string text;

        if (size >= 4)
            text.assign((const char *)data + 4, strnlen((const char *)data + 4, size - 4));
        same = strings->GetSimple(obj, &value) && value != NULL && text == value;
        strings->Release();
    }
    return same;
}

// The size of a block property's values, -1 for the other kinds.
static long BlockSize(IProperty *prop)
{
    IUnportedBlockProperty *block;

    if (prop->QueryInterface(&IID_IUnportedBlockProperty, (void **)&block) != S_OK)
        return -1;
    block->Release();
    return prop->DescribeType()->size;
}

struct sValue {
    std::string data;
};

static void CheckProperties(ITagFile *files[2], const sTags &tags, IObjectSystem *objSys)
{
    std::map<std::string, std::map<ObjID, std::string> > expected;
    std::map<std::string, IProperty *>::const_iterator pt;
    std::vector<std::string> names;
    size_t i;
    int f;

    for (f = 0; f < 2; ++f) {
        names = BlockNames(files[f]);
        for (i = 0; i < names.size(); ++i) {
            const std::string &name = names[i];
            TagFileTag tag;
            std::string block;
            size_t pos;

            if (name.compare(0, 2, "P$") != 0)
                continue;
            if ((pt = tags.props.find(name)) == tags.props.end()) {
                if (name != "P$Firer")
                    Problem("no property for " + name);
                continue;
            }
            memset(&tag, 0, sizeof(tag));
            strncpy(tag.label, name.c_str(), sizeof(tag.label) - 1);
            block = ReadBlock(files[f], &tag);
            for (pos = 0; pos + 8 <= block.size();) {
                ObjID obj = (ObjID)LE32((const uchar *)block.data() + pos);
                ulong size = LE32((const uchar *)block.data() + pos + 4);
                long want = BlockSize(pt->second);

                if (want >= 0 && (long)size != want) {
                    ++s_nSizeWrong;
                    Problem(name + ": entry size differs from the property's block");
                }
                // The game system's file holds no concrete objects.
                if (f == 1 || obj < 0)
                    expected[name][obj] = block.substr(pos + 8, size);
                pos += 8 + size;
            }
        }
    }
    for (std::map<std::string, std::map<ObjID, std::string> >::iterator e = expected.begin(); e != expected.end();
         ++e) {
        IProperty *prop = tags.props.find(e->first)->second;

        for (std::map<ObjID, std::string>::iterator v = e->second.begin(); v != e->second.end(); ++v) {
            int same;

            if (!objSys->Exists(v->first))
                continue;
            ++s_nValues;
            if (!prop->IsSimplyRelevant(v->first)) {
                ++s_nValuesMissing;
                Problem(e->first + ": a value did not load");
                continue;
            }
            same = SameValue(prop, v->first, (const uchar *)v->second.data(), v->second.size());
            if (same != 1) {
                ++s_nValuesDiffer;
                Problem(e->first + (same < 0 ? ": property of an unknown kind" : ": a value differs"));
            }
        }
    }
}

struct sFileLink {
    ObjID source, dest;
};

static void CheckLinks(ITagFile *files[2], const sTags &tags, IObjectSystem *objSys)
{
    std::map<std::string, std::map<LinkID, sFileLink> > expected;
    std::map<std::string, IRelation *>::const_iterator rt;
    std::vector<std::string> names;
    size_t i, pos;
    int f;

    for (f = 0; f < 2; ++f) {
        names = BlockNames(files[f]);
        for (i = 0; i < names.size(); ++i) {
            const std::string &name = names[i];
            TagFileTag tag;
            std::string block;

            if (name.compare(0, 2, "L$") != 0 && name.compare(0, 3, "LD$") != 0)
                continue;
            memset(&tag, 0, sizeof(tag));
            strncpy(tag.label, name.c_str(), sizeof(tag.label) - 1);
            block = ReadBlock(files[f], &tag);
            if (name[1] == '$') {
                if ((rt = tags.links.find(name)) == tags.links.end()) {
                    Problem("no relation for " + name);
                    continue;
                }
                for (pos = 0; pos + 14 <= block.size(); pos += 14) {
                    const uchar *r = (const uchar *)block.data() + pos;
                    sFileLink link = { (ObjID)LE32(r + 4), (ObjID)LE32(r + 8) };

                    // Links of the game system's file between abstract
                    // objects only (a concrete end does not exist yet).
                    if (f == 1 || (link.source < 0 && link.dest < 0))
                        expected[name.substr(2)][(LinkID)LE32(r)] = link;
                }
            } else {
                IRelation *rel;
                ulong size, opsVersion;

                if ((rt = tags.data.find(name)) == tags.data.end()) {
                    Problem("no relation for " + name);
                    continue;
                }
                rel = rt->second;
                size = rel->DescribeData()->size;
                opsVersion = block.size() >= 4 ? LE32((const uchar *)block.data()) : 0;
                for (pos = 4; pos + 4 + size <= block.size(); pos += 4 + size) {
                    LinkID id = (LinkID)LE32((const uchar *)block.data() + pos);
                    sLink link;
                    void *data;

                    if (!rel->Get(id, &link) || !objSys->Exists(link.source))
                        continue;
                    ++s_nData;
                    data = rel->GetData(id);
                    if (data == NULL || memcmp(data, block.data() + pos + 4, size) != 0) {
                        ++s_nDataDiffer;
                        Problem(name + ": link data differs");
                    }
                }
                if (pos != block.size()) {
                    ++s_nSizeWrong;
                    Problem(name + ": data records do not fill the block");
                }
                (void)opsVersion;
            }
        }
    }
    // Every expected link (both ends there) is in its relation.
    for (std::map<std::string, std::map<LinkID, sFileLink> >::iterator e = expected.begin(); e != expected.end();
         ++e) {
        IRelation *rel = tags.links.find("L$" + e->first)->second;
        std::map<std::pair<ObjID, ObjID>, int> count;

        for (std::map<LinkID, sFileLink>::iterator l = e->second.begin(); l != e->second.end(); ++l) {
            if (objSys->Exists(l->second.source) && objSys->Exists(l->second.dest))
                ++count[std::make_pair(l->second.source, l->second.dest)];
        }
        for (std::map<std::pair<ObjID, ObjID>, int>::iterator c = count.begin(); c != count.end(); ++c) {
            ILinkQuery *query = rel->Query(c->first.first, c->first.second);
            int n = 0;

            for (; !query->Done(); query->Next())
                ++n;
            query->Release();
            s_nLinks += c->second;
            if (n < c->second) {
                s_nLinksMissing += c->second - n;
                Problem("L$" + e->first + ": a link did not load");
            }
        }
    }
}

// The stand-in reader's objects against the properties and their donors.
static void CheckStandIn(ITagFile *gam, ITagFile *mis, const sTags &tags)
{
    IUnportedBlockProperty *position = NULL, *model = NULL, *scale = NULL, *extra = NULL;
    IIntProperty *renderType = NULL;
    IFloatProperty *selfIllum = NULL;
    int i, n, differ = 0;

    StandInLoadObjects(gam, mis);
    n = StandInObjectCount();
    tags.props.find("P$Position")->second->QueryInterface(&IID_IUnportedBlockProperty, (void **)&position);
    tags.props.find("P$ModelName")->second->QueryInterface(&IID_IUnportedBlockProperty, (void **)&model);
    tags.props.find("P$Scale")->second->QueryInterface(&IID_IUnportedBlockProperty, (void **)&scale);
    tags.props.find("P$ExtraLigh")->second->QueryInterface(&IID_IUnportedBlockProperty, (void **)&extra);
    tags.props.find("P$RenderTyp")->second->QueryInterface(&IID_IIntProperty, (void **)&renderType);
    tags.props.find("P$SelfIllum")->second->QueryInterface(&IID_IFloatProperty, (void **)&selfIllum);
    CHECK(position && model && scale && extra && renderType && selfIllum);
    for (i = 0; i < n && position && model && scale && extra && renderType && selfIllum; ++i) {
        const sStandInObject *o = StandInObject(i);
        uchar *pos = NULL, *name = NULL, *sc = NULL, *ex = NULL;
        int type = kRenderNormally, ok;
        float illum = 1.0f, sx = 1, sy = 1, sz = 1;

        position->Get(o->obj, (void **)&pos);
        model->Get(o->obj, (void **)&name);
        renderType->Get(o->obj, &type);
        selfIllum->Get(o->obj, &illum);
        if (scale->Get(o->obj, (void **)&sc)) {
            sx = LEFloat(sc);
            sy = LEFloat(sc + 4);
            sz = LEFloat(sc + 8);
        }
        ok = pos != NULL && LEFloat(pos) == o->pos.x && LEFloat(pos + 4) == o->pos.y && LEFloat(pos + 8) == o->pos.z
             && (pos[16] | pos[17] << 8) == o->bank && (pos[18] | pos[19] << 8) == o->pitch
             && (pos[20] | pos[21] << 8) == o->heading;
        ok = ok && name != NULL && strncmp((const char *)name, o->model, 15) == 0;
        ok = ok && type == o->renderType && illum == o->selfIllum;
        ok = ok && sx == o->scale.x && sy == o->scale.y && sz == o->scale.z;
        // ExtraLight is not inherited (desc 0x006A1648 flags 0x11); the
        // stand-in takes it from the archetypes too (the fire crystals).
        if (extra->Get(o->obj, (void **)&ex))
            ok = ok && o->hasExtraLight && LEFloat(ex) == o->extraLight && (LE32(ex + 4) != 0) == o->extraAdditive;
        else if (o->hasExtraLight)
            ++s_nStandInInherited;
        else
            ok = ok && !o->hasExtraLight;
        if (!ok && ++differ <= 3)
            printf("  stand-in object %ld differs: model %.16s/%.16s type %d/%d illum %g/%g scale %g/%g extra %d/%d\n",
                   (long)o->obj, name ? (const char *)name : "-", o->model, type, o->renderType, illum, o->selfIllum,
                   sx, o->scale.x, ex != NULL, o->hasExtraLight);
    }
    printf("  %d stand-in objects, %d differ\n", n, differ);
    CHECK(differ == 0 && n > 0);
    SafeRelease(position);
    SafeRelease(model);
    SafeRelease(scale);
    SafeRelease(extra);
    SafeRelease(renderType);
    SafeRelease(selfIllum);
    StandInFreeObjects();
}

int main()
{
    static const char *const kMissions[] = { "miss1.mis",  "miss2.mis",  "miss3.mis",  "miss4.mis",  "miss5.mis",
                                             "miss6.mis",  "miss7.mis",  "miss9.mis",  "miss10.mis", "miss11.mis",
                                             "miss12.mis", "miss13.mis", "miss14.mis", "miss15.mis", "miss16.mis",
                                             "miss17.mis", "miss18.mis" };
    IAggregate *aggregate;
    IObjectSystem *objSys;
    sTags tags;
    size_t m;

    setvbuf(stdout, NULL, _IONBF, 0);
    config_init();
    config_set_int("obj_min", -6143);
    config_set_int("obj_max", 2041);
    config_set_string("load_path", ".");

    CHECK(AppAggregateCreate(&IID_IAggregate) == S_OK);
    aggregate = AppGetObj(IAggregate);
    CHECK(LoopManagerCreate(&IID_ILoopManager, NULL, aggregate, 16) == S_OK);
    CHECK(PropertyManagerCreate() == S_OK);
    CHECK(LinkManagerCreate() == S_OK);
    CHECK(ObjectSystemCreate() == S_OK);
    DonorCacheCreate();
    CHECK(TraitManagerCreate() == S_OK);
    QuestDataCreate();
    aggregate->Init();
    aggregate->Release();
    DarkDifficultyInit();
    UnportedPropsInit();
    SetupLoop();
    objSys = AppGetObj(IObjectSystem);
    CollectTags(&tags);
    printf("%d properties and %d relations in the table; %d property and %d relation tags registered\n",
           UnportedPropCount(), UnportedRelationCount(), (int)tags.props.size(), (int)tags.links.size());

    for (m = 0; m < sizeof(kMissions) / sizeof(kMissions[0]); ++m) {
        ITagFile *files[2];
        edbFiletype loaded;
        int values = s_nValues, links = s_nLinks, data = s_nData;
        int bad = s_nValuesMissing + s_nValuesDiffer + s_nLinksMissing + s_nDataDiffer + s_nSizeWrong;

        loaded = dbLoad(kMissions[m], kFiletypeAll);
        files[0] = TagFileOpen(dbGameSysName(), kTagOpenRead);
        files[1] = TagFileOpen(kMissions[m], kTagOpenRead);
        CHECK(loaded == (kFiletypeGAM | kFiletypeMIS | kFiletypeMAP) && files[0] && files[1]);
        if (files[0] && files[1]) {
            CheckProperties(files, tags, objSys);
            CheckLinks(files, tags, objSys);
            printf("%-10s %6d values, %5d links, %5d link data, %d problems\n", kMissions[m], s_nValues - values,
                   s_nLinks - links, s_nData - data,
                   s_nValuesMissing + s_nValuesDiffer + s_nLinksMissing + s_nDataDiffer + s_nSizeWrong - bad);
            CheckStandIn(files[0], files[1], tags);
        }
        SafeRelease(files[0]);
        SafeRelease(files[1]);
    }
    printf("all: %d values (%d missing, %d differ), %d links (%d missing), %d link data (%d differ), %d sizes wrong\n",
           s_nValues, s_nValuesMissing, s_nValuesDiffer, s_nLinks, s_nLinksMissing, s_nData, s_nDataDiffer,
           s_nSizeWrong);
    CHECK(s_nValuesMissing == 0 && s_nValuesDiffer == 0 && s_nLinksMissing == 0 && s_nDataDiffer == 0
          && s_nSizeWrong == 0 && s_Problems.empty());

    dbReset();
    UnportedPropsTerm();
    DarkDifficultyTerm();
    objSys->Release();
    DispatchShutdown();
    printf("stand-in: %d objects with an inherited ExtraLight the original does not inherit\n", s_nStandInInherited);
    printf("%s: %d failure(s), %d CriticalMsg(s)\n", s_nFailures == 0 ? "PASS" : "FAIL", s_nFailures, s_nCritical);
    AppOnExit();
    return s_nFailures != 0;
}
