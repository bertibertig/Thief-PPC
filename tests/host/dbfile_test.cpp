// Thief PPC host test: the database load (Dark/dbfile.cpp), file variables
// (filevar.cpp), the quest database (quest.cpp, quesloop.cpp), quest
// variable properties (questprp.cpp) and the difficulty preparation
// (drkdiff.cpp), against the behaviour read from Dromed.exe 1.37 (the
// script messages go to a logging stand-in of the script manager). The
// database messages go through the real loop manager and DispatchMsg to
// a base mode with the file variable client, the quest client and a
// stand-in for the object system's client (which forwards them to
// IObjectSystem::DatabaseNotify, as 0x00425890 does). With THIEF_ROOT,
// dbLoad("miss1.mis") loads dark.gam and the mission like the game.
//
//   tools/host_run.sh --build-only
//   O=.host-out/obj
//   g++ -m32 -g -std=gnu++98 -iquote retro68/Dark -iquote retro68/Tech/comtools \
//       -iquote retro68/Tech/cpptools -iquote retro68/Tech/lg -iquote retro68/Tech/appcore \
//       -iquote retro68/Tech/config -iquote retro68/Tech/tagfile -iquote retro68/Tech/darkloop \
//       -iquote retro68/Tech/script \
//       -iquote retro68/Platform -idirafter retro68/Platform/win32-include tests/host/dbfile_test.cpp \
//       $O/Dark_objsys.cpp.o $O/Dark_objquery.cpp.o $O/Dark_objremap.cpp.o \
//       $O/Dark_propguid.cpp.o $O/Dark_dataops.cpp.o $O/Dark_nameprop.cpp.o \
//       $O/Dark_property.cpp.o $O/Dark_propface.cpp.o $O/Dark_propman.cpp.o \
//       $O/Dark_propmix.cpp.o $O/Dark_propnull.cpp.o $O/Dark_propsave.cpp.o \
//       $O/Dark_propstor.cpp.o $O/Dark_strprop.cpp.o $O/Dark_link*.o $O/Dark_lnk*.o \
//       $O/Dark_querynul.cpp.o $O/Dark_rel*.o $O/Dark_trai*.o $O/Dark_trcache.cpp.o \
//       $O/Dark_donorq.cpp.o $O/Dark_dbfile.cpp.o $O/Dark_filevar.cpp.o $O/Dark_quest*.o \
//       $O/Dark_quesloop.cpp.o $O/Dark_quesscpt.cpp.o $O/Dark_drkdiff.cpp.o $O/Dark_dispatch.cpp.o $O/Dark_cfgtool.c.o $O/Tech_timer_tmwin32.c.o \
//       $O/Tech_darkloop_*.o $O/Tech_comtools_*.o $O/Tech_cpptools_*.o \
//       $O/Tech_script_multparm.cpp.o $O/Tech_script_persist.cpp.o $O/Tech_script_scrptmsg.cpp.o \
//       $O/Tech_lg_appagg.cpp.o $O/Tech_lg_hashfns.cpp.o $O/Tech_lg_lglog.cpp.o \
//       $O/Tech_lg_datapath.cpp.o $O/Tech_appcore_appcore.cpp.o $O/Tech_config_*.o \
//       $O/Tech_tagfile_*.o $O/Tech_dstruct_hash.c.o $O/Platform_msvc_qsort.c.o \
//       $O/Platform_win32_file.c.o $O/Platform_thief_trace.c.o $O/Platform_win32_ini.c.o \
//       $O/Platform_win32_mapping.c.o -o dbfile_test
//   THIEF_ROOT="$THIEF_INSTALL_DIR" ./dbfile_test

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "aggmemb.h"
#include "appagg.h"
#include "appcore.h"
#include "config.h"
#include "dbfile.h"
#include "diffscrm.h"
#include "dispatch.h"
#include "drkdiff.h"
#include "filevar.h"
#include "iobjsys.h"
#include "linkman.h"
#include "lnkquery.h"
#include "loopapi.h"
#include "netprops.h"
#include "osysbase.h"
#include "playrobj.h"
#include "propface.h"
#include "propman.h"
#include "quesloop.h"
#include "questapi.h"
#include "questprp.h"
#include "quesscpt.h"
#include "relation.h"
#include "scrptapi.h"
#include "tagfile.h"
#include "thief_platform.h"
#include "traitman.h"
#include "trcache.h"
#include "UnportedSim.h"
#include "app_stubs.h"
#include "script_stubs.h"

HRESULT PropertyManagerCreate();

extern "C" DWORD timeGetTime(void)
{
    return 0;
}
extern "C" void ThiefLog(const char *, ...) {}
extern "C" void ThiefLogAlways(const char *, ...) {}
// The host tests have no sim manager (dbfile.cpp asks the aggregate for
// it), no campaign (filevar.cpp, quesloop.cpp), no script library (the
// script manager below is the test's) and no command scripts (cfgtool.c's
// run_config_script).
DEFINE_LG_GUID(IID_ISimManager, 0x319);
DEFINE_LG_GUID(IID_ICampaign, 0x1E5);
DEFINE_LG_GUID(IID_IScriptMan, 0xCF);
extern "C" void CommandRunScript(const char *) {}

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
    if (!s_Log.empty())
        s_Log += ' ';
    s_Log += buffer;
}

static int Expect(const char *expected)
{
    int ok = s_Log == expected;

    if (!ok)
        printf("  log:      %s\n  expected: %s\n", s_Log.c_str(), expected);
    s_Log.clear();
    return ok;
}

#define CHECK_LOG(expected) CHECK(Expect(expected))

// Stand-ins of the modules that are not part of this test.
ObjID gPlayerObj;
int ObjNetworkCategory(ObjID)
{
    return kObjNetworkNone;
}

// The script manager logs the messages sent into the test's log
// (TurnOn/TurnOff, Difficulty and QuestChange).
class cLogScriptMan : public cTestScriptMan {
public:
    virtual HRESULT SendMessage(sScrMsg *msg, sMultiParm *)
    {
        if (strcmp(msg->message, "Difficulty") == 0)
            Log("Difficulty%d:%d", ((sDiffScrMsg *)msg)->difficulty, msg->to);
        else if (strcmp(msg->message, "QuestChange") == 0)
            Log("%s@%d:%d>%d", ((sQuestMsg *)msg)->m_pName, msg->to, ((sQuestMsg *)msg)->m_oldValue,
                ((sQuestMsg *)msg)->m_newValue);
        else
            Log("%s:%d", msg->message, msg->to);
        return S_OK;
    }
};

static cLogScriptMan s_ScriptMan;

// UnportedSim.h: the stand-ins log into the test's log.
void StandInObjSetSelfLocked(ObjID obj, int locked)
{
    Log("lock%d:%d", locked != 0, obj);
}
void StandInDoorSlam(ObjID obj, int closed)
{
    Log("%s:%d", closed ? "close" : "open", obj);
}
void StandInDestroyContents(IObjectSystem *, ObjID obj)
{
    Log("contents:%d", obj);
}

// A tag file in memory: blocks by tag, each with its version and bytes.
class cMemTagFile : public ITagFile {
public:
    struct sBlock {
        TagVersion version;
        std::string data;
    };

    cMemTagFile(TagFileOpenMode mode) : m_nRefs(1), m_Mode(mode), m_pCurrent(NULL), m_nPos(0) {}

    void SetMode(TagFileOpenMode mode) { m_Mode = mode; }
    std::map<std::string, sBlock> m_Blocks;

    virtual long QueryInterface(const void *, void **object)
    {
        *object = NULL;
        return E_NOINTERFACE;
    }
    virtual ulong AddRef() { return ++m_nRefs; }
    virtual ulong Release()
    {
        if (--m_nRefs != 0)
            return m_nRefs;
        delete this;
        return 0;
    }
    virtual const TagVersion *GetVersion()
    {
        static const TagVersion v = { 0, 1 };
        return &v;
    }
    virtual TagFileOpenMode OpenMode() { return m_Mode; }
    virtual long OpenBlock(const TagFileTag *tag, TagVersion *version)
    {
        std::string name(tag->label, strnlen(tag->label, sizeof(tag->label)));

        if (m_Mode == kTagOpenWrite) {
            m_pCurrent = &m_Blocks[name];
            m_pCurrent->version = *version;
            m_pCurrent->data.clear();
        } else {
            std::map<std::string, sBlock>::iterator it = m_Blocks.find(name);

            if (it == m_Blocks.end())
                return TAGFILE_E_FAIL;
            m_pCurrent = &it->second;
            *version = m_pCurrent->version;
        }
        m_nPos = 0;
        return TAGFILE_OK;
    }
    virtual long CloseBlock()
    {
        m_pCurrent = NULL;
        return TAGFILE_OK;
    }
    virtual const TagFileTag *CurrentBlock() { return NULL; }
    virtual ulong BlockSize(const TagFileTag *) { return (ulong)-1; }
    virtual ITagFileIter *Iterate() { return NULL; }
    virtual long Seek(ulong offset, TagFileSeekMode) { return TAGFILE_E_FAIL; }
    virtual ulong Tell() { return m_nPos; }
    virtual ulong TellFromEnd() { return m_pCurrent ? m_pCurrent->data.size() - m_nPos : 0; }
    virtual long Read(char *buffer, int length)
    {
        int n;

        if (m_pCurrent == NULL)
            return -1;
        n = (int)m_pCurrent->data.size() - (int)m_nPos;
        if (n > length)
            n = length;
        if (n < 0)
            n = 0;
        memcpy(buffer, m_pCurrent->data.data() + m_nPos, n);
        m_nPos += n;
        return n;
    }
    virtual long Write(const char *buffer, int length)
    {
        if (m_pCurrent == NULL)
            return -1;
        m_pCurrent->data.append(buffer, length);
        m_nPos += length;
        return length;
    }
    virtual long Move(char *buffer, int length)
    {
        return m_Mode == kTagOpenWrite ? Write(buffer, length) : Read(buffer, length);
    }

private:
    ulong m_nRefs;
    TagFileOpenMode m_Mode;
    sBlock *m_pCurrent;
    ulong m_nPos;
};

// The object system's loop client (Dromed.exe 0x00425890, its database
// part): every database message to IObjectSystem::DatabaseNotify. The
// test also counts the messages.
DEFINE_LG_GUID(LOOPID_TestObjSys, 0x7F0);
DEFINE_LG_GUID(LOOPMODE_TestBase, 0x7F1);
static std::vector<ulong> s_Msgs;

static eLoopMessageResult ObjSysReceive(void *, eLoopMessage message, tLoopMessageData data)
{
    const sDatabaseMsg *msg = (const sDatabaseMsg *)data;
    IObjectSystem *objSys;

    if (message == kMsgDatabase) {
        s_Msgs.push_back(msg->msg);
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

static std::string Msgs()
{
    std::string out;
    char buffer[16];
    size_t i;

    for (i = 0; i < s_Msgs.size(); ++i) {
        snprintf(buffer, sizeof(buffer), "%s%lX", out.empty() ? "" : " ", s_Msgs[i]);
        out += buffer;
    }
    s_Msgs.clear();
    return out;
}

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

// A mission and a game system variable.
struct sTestVar {
    int a;
    short b;
    char c[2];
};
extern const sFileVarDesc kMissionVarDesc;
const sFileVarDesc kMissionVarDesc = { kMissionVar, { "TESTMVAR" }, "Test", "sTestVar", { 1, 2 }, { 1, 0 },
                                              NULL, "lwb2" };
extern const sFileVarDesc kGameVarDesc;
const sFileVarDesc kGameVarDesc = { kGameSysVar, { "TESTGVAR" }, "Test", "sTestVar", { 1, 0 }, { 1, 0 },
                                           "thief", "lwb2" };
static cFileVar<sTestVar, &kMissionVarDesc> gMissionVar;
static cFileVar<sTestVar, &kGameVarDesc> gGameVar;

static void DispatchDb(ulong msg, ITagFile *file)
{
    sDatabaseMsg data = { msg, file };

    DispatchMsg(kMsgDatabase, (tLoopMessageData)&data);
}

static void TestFileVars()
{
    cMemTagFile *file = new cMemTagFile(kTagOpenWrite);
    const std::string *data;

    printf("file variables\n");
    gMissionVar.a = 0x01020304;
    gMissionVar.b = 0x0506;
    gMissionVar.c[0] = 7;
    gGameVar.a = 9;
    // Save: the mission's variable only (no mission partition for the
    // game system's); bytes little-endian.
    DispatchDb(kFiletypeMIS | kDatabaseSave, file);
    CHECK(file->m_Blocks.count("TESTMVAR") == 1 && file->m_Blocks.count("TESTGVAR") == 0);
    data = &file->m_Blocks["TESTMVAR"].data;
    CHECK(data->size() == 8 && memcmp(data->data(), "\x04\x03\x02\x01\x06\x05\x07", 7) == 0);
    CHECK(file->m_Blocks["TESTMVAR"].version.major == 1 && file->m_Blocks["TESTMVAR"].version.minor == 2);
    CHECK(gMissionVar.a == 0x01020304 && gMissionVar.b == 0x0506);
    // A reset without partitions clears both files' variables.
    DispatchDb(kDatabaseReset, NULL);
    CHECK(gMissionVar.a == 0 && gGameVar.a == 0);
    file->SetMode(kTagOpenRead);
    DispatchDb(kFiletypeMIS | kDatabaseLoad, file);
    CHECK(gMissionVar.a == 0x01020304 && gMissionVar.b == 0x0506 && gMissionVar.c[0] == 7);
    // Older than the last good version: not loaded.
    file->m_Blocks["TESTMVAR"].version.major = 0;
    DispatchDb(kDatabaseReset, NULL);
    DispatchDb(kFiletypeMIS | kDatabaseLoad, file);
    CHECK(gMissionVar.a == 0);
    // A variable of another game is left alone.
    file->m_Blocks["TESTGVAR"] = file->m_Blocks["TESTMVAR"];
    file->m_Blocks["TESTGVAR"].version.major = 1;
    config_set_string("game", "dark");
    DispatchDb(kFiletypeGAM | kDatabaseLoad, file);
    CHECK(gGameVar.a == 0);
    config_set_string("game", "thief");
    DispatchDb(kFiletypeGAM | kDatabaseLoad, file);
    CHECK(gGameVar.a == 0x01020304);
    config_unset("game");
    file->Release();
}

static std::string QuestDump(IQuestData *quest, eQuestDataType type)
{
    IQuestDataIter *iter = quest->Iter(type);
    std::string out;
    char buffer[128];

    for (; !iter->Done(); iter->Next()) {
        snprintf(buffer, sizeof(buffer), "%s%s=%d", out.empty() ? "" : " ", iter->Name(), iter->Value());
        out += buffer;
    }
    iter->Release();
    return out;
}

static std::string s_Moved;
static size_t s_MovePos;
static long WriteMove(void *buf, size_t elsize, size_t nelem)
{
    s_Moved.append((const char *)buf, elsize * nelem);
    return (long)(elsize * nelem);
}
static long ReadMove(void *buf, size_t elsize, size_t nelem)
{
    size_t n = elsize * nelem;

    if (s_MovePos + n > s_Moved.size())
        n = s_Moved.size() - s_MovePos;
    memcpy(buf, s_Moved.data() + s_MovePos, n);
    s_MovePos += n;
    return (long)n;
}

static void TestQuest(IObjectSystem *objSys)
{
    IQuestData *quest = AppGetObj(IQuestData);
    ObjID a = objSys->Create(ROOT_ARCHETYPE, kObjectConcrete), b = objSys->Create(ROOT_ARCHETYPE, kObjectConcrete);
    cMemTagFile *file;

    printf("quest data\n");
    CHECK(quest->DeleteAll() == S_OK);
    // Create, Set (an unknown name becomes a campaign entry), Get, Exists,
    // case-insensitive names.
    CHECK(quest->Create("goal_state_0", 0, kQuestDataMission) == S_OK);
    CHECK(quest->Set("GOAL_STATE_0", 1) == S_OK);
    CHECK(quest->Get("Goal_State_0") == 1 && quest->Exists("goal_STATE_0"));
    CHECK(quest->Set("Difficulty", 2) == S_OK);
    CHECK(QuestDump(quest, kQuestDataCampaign) == "Difficulty=2");
    CHECK(quest->Get("nothing") == 0 && !quest->Exists("nothing"));
    CHECK_LOG("");
    // Subscriptions: every change (also to the same value) goes to each
    // subscriber, the newest first; subscribing twice is S_FALSE.
    CHECK(quest->SubscribeMsg(a, "goal_state_0", kQuestDataUnknown) == S_OK);
    CHECK(quest->SubscribeMsg(b, "goal_state_0", kQuestDataUnknown) == S_OK);
    CHECK(quest->SubscribeMsg(a, "goal_state_0", kQuestDataUnknown) == S_FALSE);
    CHECK(quest->Set("goal_state_0", 1) == S_OK);
    char expected[256];
    snprintf(expected, sizeof(expected), "goal_state_0@%d:1>1 goal_state_0@%d:1>1", b, a);
    CHECK_LOG(expected);
    // Subscribing to a new name makes it (value 0, the given type).
    CHECK(quest->SubscribeMsg(a, "map_page", kQuestDataUnknown) == S_OK);
    CHECK(quest->Exists("map_page") && QuestDump(quest, kQuestDataUnknown) == "map_page=0");
    snprintf(expected, sizeof(expected), "");
    CHECK_LOG("");
    CHECK(quest->UnsubscribeMsg(b, "goal_state_0") == S_OK);
    CHECK(quest->UnsubscribeMsg(b, "goal_state_0") == S_FALSE);
    CHECK(quest->Create("goal_state_0", 3, kQuestDataMission) == S_OK);
    snprintf(expected, sizeof(expected), "goal_state_0@%d:1>3", a);
    CHECK_LOG(expected);
    // A deleted object's subscriptions go.
    objSys->Destroy(a);
    CHECK(quest->Set("goal_state_0", 4) == S_OK && quest->Set("map_page", 1) == S_OK);
    CHECK_LOG("");
    // Delete unsubscribes.
    CHECK(quest->SubscribeMsg(b, "map_page", kQuestDataUnknown) == S_OK);
    CHECK(quest->Delete("MAP_PAGE") == S_OK && !quest->Exists("map_page"));
    CHECK(quest->Delete("map_page") == S_FALSE);
    CHECK(quest->Create("map_page", 5, kQuestDataUnknown) == S_OK);
    CHECK_LOG("");
    // Save: the mission's entries and the unknown ones; Load creates them
    // with the type given.
    s_Moved.clear();
    CHECK(quest->Save(WriteMove, kQuestDataMission) == S_OK);
    CHECK(s_Moved.size() == (4 + 13 + 4) + (4 + 9 + 4));
    CHECK(quest->DeleteAllType(kQuestDataMission) == S_OK);
    CHECK(QuestDump(quest, kQuestDataMission) == "" && quest->Exists("map_page") && quest->Exists("difficulty"));
    CHECK(quest->DeleteAllType(kQuestDataUnknown) == S_OK && !quest->Exists("map_page"));
    s_MovePos = 0;
    CHECK(quest->Load(ReadMove, kQuestDataMission) == S_OK);
    CHECK(quest->Get("goal_state_0") == 4 && quest->Get("map_page") == 5);
    CHECK(QuestDump(quest, kQuestDataCampaign) == "Difficulty=2");
    // A cut-off file fails.
    s_Moved.resize(s_Moved.size() - 2);
    s_MovePos = 0;
    CHECK(quest->Load(ReadMove, kQuestDataMission) == E_FAIL);
    // QUEST_DB through the tag file: little-endian, exactly version 0.1.
    file = new cMemTagFile(kTagOpenWrite);
    QuestDataSaveTagFile(kQuestDataMission, file);
    CHECK(file->m_Blocks.count("QUEST_DB") == 1);
    CHECK(memcmp(file->m_Blocks["QUEST_DB"].data.data(), "\x0D\0\0\0", 4) == 0 ||
          memcmp(file->m_Blocks["QUEST_DB"].data.data(), "\x09\0\0\0", 4) == 0);
    quest->DeleteAllType(kQuestDataMission);
    file->SetMode(kTagOpenRead);
    QuestDataLoadTagFile(kQuestDataMission, file);
    CHECK(quest->Get("goal_state_0") == 4 && quest->Get("map_page") == 5);
    file->m_Blocks["QUEST_DB"].version.minor = 2;
    quest->DeleteAllType(kQuestDataMission);
    QuestDataLoadTagFile(kQuestDataMission, file);
    CHECK(!quest->Exists("goal_state_0"));
    file->Release();
    // The loop client: a reset drops the mission's entries and the
    // subscriptions, not the campaign's.
    CHECK(quest->Create("goal_state_0", 4, kQuestDataMission) == S_OK);
    CHECK(quest->SubscribeMsg(b, "difficulty", kQuestDataCampaign) == S_OK);
    DispatchDb(kDatabaseReset, NULL);
    CHECK(!quest->Exists("goal_state_0") && quest->Get("Difficulty") == 2);
    CHECK(quest->Set("Difficulty", 2) == S_OK);
    CHECK_LOG("");
    objSys->Destroy(b);
    quest->Release();
}

static void TestDifficulty(IObjectSystem *objSys)
{
    IQuestData *quest = AppGetObj(IQuestData);
    IPropertyManager *propMan = AppGetObj(IPropertyManager);
    IProperty *prop;
    IQuestVarProperty *destroy = NULL, *lock = NULL, *close = NULL, *turnOn = NULL, *script = NULL;
    ObjID objs[4];
    int i;
    char expected[256];

    printf("difficulty\n");
    const char *names[] = { "DiffDestroy", "DiffLock", "DiffClose", "DiffTurnOn", "DiffScript" };
    IQuestVarProperty **props[] = { &destroy, &lock, &close, &turnOn, &script };
    for (i = 0; i < 5; ++i) {
        prop = propMan->GetPropertyNamed(names[i]);
        CHECK(prop != NULL && prop->QueryInterface(&IID_IQuestVarProperty, (void **)props[i]) == S_OK);
        SafeRelease(prop);
    }
    for (i = 0; i < 4; ++i)
        objs[i] = objSys->Create(ROOT_ARCHETYPE, kObjectConcrete);
    // Bits: 1 normal, 2 hard, 4 expert.
    destroy->Set(objs[0], 4);
    destroy->Set(objs[1], 3);
    lock->Set(objs[0], 2);
    close->Set(objs[2], 1);
    turnOn->Set(objs[3], 6);
    script->Set(objs[3], 2);
    quest->Create("GOAL_STATE_0", 0, kQuestDataMission);
    quest->Create("GOAL_STATE_1", 0, kQuestDataMission);
    quest->Create("GOAL_VISIBLE_1", 1, kQuestDataMission);
    quest->Create("GOAL_MIN_DIFF_1", 2, kQuestDataMission);
    quest->Create("GOAL_STATE_2", 0, kQuestDataMission);
    quest->Create("GOAL_MAX_DIFF_2", 0, kQuestDataMission);
    quest->Create("GOAL_STATE_4", 0, kQuestDataMission); // after a gap: not looked at
    quest->Create("GOAL_MAX_DIFF_4", 0, kQuestDataMission);
    quest->Set("Difficulty", 1);
    CHECK(destroy->Matches(objs[1]) && !destroy->Matches(objs[0]) && !destroy->Matches(objs[3]));
    DarkPrepLevelForDifficulty();
    // objs[1] goes before its lock is looked at.
    snprintf(expected, sizeof(expected), "contents:%d lock1:%d open:%d TurnOn:%d Difficulty1:%d", objs[1], objs[0],
             objs[2], objs[3], objs[3]);
    CHECK_LOG(expected);
    CHECK(objSys->Exists(objs[0]) && !objSys->Exists(objs[1]));
    CHECK(quest->Get("GOAL_STATE_0") == 0 && quest->Get("GOAL_STATE_1") == 2 && quest->Get("GOAL_VISIBLE_1") == 0);
    CHECK(quest->Get("GOAL_STATE_2") == 2 && quest->Exists("GOAL_VISIBLE_2") && quest->Get("GOAL_STATE_4") == 0);
    // QueryAllMatches(0): the objects that do not match.
    IObjectQuery *query = destroy->QueryAllMatches(kQVarNoMatch);
    CHECK(!query->Done() && query->Object() == objs[0]);
    query->Next();
    CHECK(query->Done());
    query->Release();
    quest->Set("Difficulty", 2);
    DarkPrepLevelForDifficulty();
    snprintf(expected, sizeof(expected), "contents:%d open:%d TurnOn:%d", objs[0], objs[2], objs[3]);
    CHECK_LOG(expected);
    CHECK(!objSys->Exists(objs[0]));
    for (i = 2; i < 4; ++i)
        objSys->Destroy(objs[i]);
    quest->DeleteAllType(kQuestDataMission);
    quest->Delete("Difficulty");
    s_Log.clear();
    for (i = 0; i < 5; ++i)
        (*props[i])->Release();
    propMan->Release();
    quest->Release();
}

static void TestSaveTagFile()
{
    cMemTagFile *file = new cMemTagFile(kTagOpenWrite);

    printf("dbSaveTagFile\n");
    s_Msgs.clear();
    CHECK(dbSaveTagFile(file, kFiletypeMIS) == kFiletypeMIS);
    CHECK(Msgs() == "11102");
    CHECK(file->m_Blocks["FILE_TYPE"].data == std::string("\x00\x11\x01\x00", 4));
    CHECK(file->m_Blocks.count("GAM_FILE") == 1 && file->m_Blocks["GAM_FILE"].data.size() == 256);
    // MIS and MAP share the partition bit 0x100, so a mission alone
    // names no map file (as in 1.37: filetype & 0x20900).
    CHECK(file->m_Blocks.count("MAP_FILE") == 0 && file->m_Blocks.count("MIS_FILE") == 0);
    CHECK(file->m_Blocks.count("QUEST_DB") == 1 && file->m_Blocks.count("TESTMVAR") == 1);
    file->Release();
}

static int CountBlockRecords(const char *name, const char *tagName, int recordSize)
{
    ITagFile *file = TagFileOpen(name, kTagOpenRead);
    TagFileTag tag;
    TagVersion found = { 0x7FFF, 0 };
    int size = -1;

    if (file == NULL)
        return -1;
    memset(&tag, 0, sizeof(tag));
    strncpy(tag.label, tagName, sizeof(tag.label) - 1);
    if (file->OpenBlock(&tag, &found) >= 0) {
        size = (int)file->TellFromEnd() / recordSize;
        file->CloseBlock();
    }
    file->Release();
    return size;
}

static void TestGameData(IObjectSystem *objSys)
{
    IQuestData *quest = AppGetObj(IQuestData);
    IPropertyManager *propMan = AppGetObj(IPropertyManager);
    ILinkManager *linkMan = AppGetObj(ILinkManager);
    IRelation *metaProps = linkMan->GetRelationNamed("MetaProp");
    IProperty *prop = propMan->GetPropertyNamed("DiffDestroy");
    IQuestVarProperty *destroy = NULL;
    IObjectQuery *objs;
    ILinkQuery *lq;
    int links = 0, expectedLinks, value = 0, concrete = 0;
    char name[64];

    printf("game data\n");
    expectedLinks = CountBlockRecords("dark.gam", "L$MetaProp", 14) + CountBlockRecords("miss1.mis", "L$MetaProp", 14);
    CHECK(prop != NULL && prop->QueryInterface(&IID_IQuestVarProperty, (void **)&destroy) == S_OK);
    // The game's load: everything from the mission, dark.gam through its
    // GAM_FILE.
    CHECK(dbLoad("miss1.mis", kFiletypeAll) == (kFiletypeGAM | kFiletypeMIS | kFiletypeMAP));
    CHECK(Msgs() == "0 40201 40204 31901 31904 404 4");
    dbCurrentFile(name, sizeof(name));
    printf("  current file %s, game system %s\n", name, dbGameSysName());
    CHECK(strcmp(name, "miss1.mis") == 0 && strcasecmp(dbGameSysName(), "dark.gam") == 0);
    objs = objSys->Iter(kObjectAll);
    for (; !objs->Done(); objs->Next()) {
        concrete += objs->Object() > 0;
        for (lq = metaProps->Query(objs->Object(), LINKOBJ_WILDCARD); !lq->Done(); lq->Next())
            ++links;
        lq->Release();
    }
    objs->Release();
    printf("  %d MetaProp links (blocks: %d), %d concrete objects\n", links, expectedLinks, concrete);
    // dark.gam has one link from concrete object 1, which does not exist
    // while the game system loads: dropped, as 0x004ECEA0 does.
    CHECK(links == expectedLinks - 1 && links > 0 && concrete > 0);
    printf("  QUEST_DB: %s\n", QuestDump(quest, kQuestDataMission).c_str());
    CHECK(quest->Get("map_min_page") == 1 && quest->Get("map_max_page") == 1);
    CHECK(quest->Exists("goal_state_0") && quest->Get("goal_state_0") == 0 && quest->Get("goal_visible_0") == 1);
    CHECK(destroy->Get(215, &value) && value == 4);
    // Normal difficulty keeps object 215, expert destroys it.
    quest->Set("Difficulty", 0);
    DarkPrepLevelForDifficulty();
    CHECK(objSys->Exists(215));
    quest->Set("Difficulty", 2);
    DarkPrepLevelForDifficulty();
    CHECK(!objSys->Exists(215) && quest->Get("goal_state_0") == 0);
    s_Log.clear();
    // A missing game system: the load stops, everything is post-loaded.
    CHECK(dbMergeLoad("nothing.mis", kFiletypeAll) == 0);
    dbReset();
    CHECK(Msgs() == "0");
    CHECK(!quest->Exists("goal_state_0"));
    SafeRelease(destroy);
    SafeRelease(prop);
    metaProps->Release();
    linkMan->Release();
    propMan->Release();
    quest->Release();
}

int main()
{
    IAggregate *aggregate;
    IObjectSystem *objSys;

    setvbuf(stdout, NULL, _IONBF, 0);
    config_init();
    config_set_int("obj_min", -6143);
    config_set_int("obj_max", 2041);
    config_set_string("load_path", ".");

    CHECK(AppAggregateCreate(&IID_IAggregate) == S_OK);
    aggregate = AppGetObj(IAggregate);
    TestScriptManCreate(aggregate, &s_ScriptMan);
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
    SetupLoop();
    objSys = AppGetObj(IObjectSystem);
    objSys->Reset();
    dbBuildDefault();
    CHECK(Msgs() == "0 3");

    TestFileVars();
    s_Msgs.clear();
    TestQuest(objSys);
    TestDifficulty(objSys);
    TestSaveTagFile();
    if (getenv("THIEF_ROOT") != NULL)
        TestGameData(objSys);

    DarkDifficultyTerm();
    objSys->Release();
    DispatchShutdown();
    printf("%s: %d failure(s), %d CriticalMsg(s)\n", s_nFailures == 0 ? "PASS" : "FAIL", s_nFailures, s_nCritical);
    AppOnExit();
    return s_nFailures != 0;
}
