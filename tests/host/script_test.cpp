// Thief PPC host test: the script library (Tech/script) against the
// behaviour read from Dromed.exe 1.37: a statically registered module with
// two classes, objects given scripts, BeginScript/EndScript, messages sent
// (reply, block, kScrObjIDAll), posted and timed (one shot, periodic,
// killed) and pumped, actions deferred while an object is being sent to,
// script data set/get/clear, the null service, and a SaveLoad round trip
// in 1.37's little-endian SCRIPTSTATE format.
//
//   tools/host_run.sh --build-only
//   g++ -m32 -g -std=gnu++98 -fsanitize=address -iquote retro68/Tech/script -iquote retro68/Tech/comtools \
//       -iquote retro68/Tech/cpptools -iquote retro68/Tech/lg -iquote retro68/Tech/appcore \
//       -iquote retro68/Platform -idirafter retro68/Platform/win32-include \
//       tests/host/script_test.cpp .host-out/obj/Tech_script_*.o .host-out/obj/Tech_comtools_*.o \
//       .host-out/obj/Tech_cpptools_*.o .host-out/obj/Tech_lg_appagg.cpp.o \
//       .host-out/obj/Tech_lg_hashfns.cpp.o .host-out/obj/Tech_lg_lglog.cpp.o \
//       .host-out/obj/Tech_lg_datapath.cpp.o .host-out/obj/Tech_appcore_appcore.cpp.o \
//       .host-out/obj/Platform_msvc_qsort.c.o -o script_test && ./script_test
//   (without -fsanitize=address where the 32-bit ASan runtime is missing)

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aggmemb.h"
#include "appagg.h"
#include "appcore.h"
#include "nullsrv.h"
#include "scrptapi.h"
#include "app_stubs.h"

#include <strings.h>

extern "C" void ThiefLog(const char *, ...) {}
extern "C" void ThiefLogAlways(const char *, ...) {}
// The platform's pieces datapath.cpp and the script library use.
extern "C" int _stricmp(const char *left, const char *right)
{
    return strcasecmp(left, right);
}
extern "C" FILE *ThiefFOpen(const char *, const char *)
{
    return NULL;
}
extern "C" DWORD GetFileAttributesA(LPCSTR)
{
    return 0xFFFFFFFF;
}

static int s_nFailures;
static int s_nCritical;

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

static ulong s_Time = 1000;
static ulong TimeFunc()
{
    return s_Time;
}

static char s_Log[2048];

static void Note(const char *format, ...)
{
    size_t n = strlen(s_Log);
    va_list args;

    va_start(args, format);
    vsnprintf(s_Log + n, sizeof(s_Log) - n, format, args);
    va_end(args);
}

static IScriptMan *s_pScriptMan;

// ---------------------------------------------------------------------
// The test module "testmod": Alpha and Beta.

static int s_nLiveScripts;

class cTestScript : public IScript {
public:
    cTestScript(const char *className, ObjID obj) : m_pszClass(className), m_Obj(obj), m_nRefs(1)
    {
        ++s_nLiveScripts;
    }
    virtual ~cTestScript() { --s_nLiveScripts; }

    virtual HRESULT QueryInterface(REFIID, void **ppObject)
    {
        *ppObject = NULL;
        return E_NOINTERFACE;
    }
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release()
    {
        ULONG refs = --m_nRefs;

        if (refs == 0)
            delete this;
        return refs;
    }
    virtual const char *GetClassName() { return m_pszClass; }
    virtual HRESULT ReceiveMessage(sScrMsg *msg, sMultiParm *reply, eScrTraceAction)
    {
        Note("%s@%d:%s", m_pszClass, m_Obj, msg->message);
        if (strcmp(msg->message, "Timer") == 0)
            Note("(%s,%d)", (const char *)((sScrTimerMsg *)msg)->name, (int)msg->data);
        if (strcmp(msg->message, "Post") == 0 && msg->data.type == kMT_String)
            Note("(%s)", msg->data.psz);
        Note(" ");
        if (strcmp(m_pszClass, "Alpha") == 0) {
            if (strcmp(msg->message, "Ping") == 0 && reply != NULL) {
                cMultiParm answer((int)msg->data + 1);

                CopyParm(reply, &answer);
            }
            if (strcmp(msg->message, "Block") == 0)
                msg->flags |= kSMF_MsgBlock;
        } else {
            if (strcmp(msg->message, "Forget") == 0) {
                // Deferred: the object is being sent to.
                s_pScriptMan->ForgetObj(m_Obj);
                Note("[wants %d] ", s_pScriptMan->WantsMessage(m_Obj, "x"));
            }
            if (strcmp(msg->message, "Fail") == 0)
                return E_FAIL;
        }
        return S_OK;
    }

private:
    const char *m_pszClass;
    ObjID m_Obj;
    ULONG m_nRefs;
};

static IScript *AlphaFactory(const char *, ObjID obj)
{
    return new cTestScript("Alpha", obj);
}

static IScript *BetaFactory(const char *, ObjID obj)
{
    return new cTestScript("Beta", obj);
}

static const sScrClassDesc kClasses[] = {
    { "testmod", "Alpha", kScrRootScript, AlphaFactory },
    { "testmod", "Beta", kScrRootScript, BetaFactory },
};

static int s_nLiveModules;

class cTestModule : public IScriptModule {
public:
    cTestModule(const char *name) : m_nRefs(1)
    {
        snprintf(m_szName, sizeof(m_szName), "%s", name);
        ++s_nLiveModules;
    }
    virtual ~cTestModule() { --s_nLiveModules; }

    virtual HRESULT QueryInterface(REFIID, void **ppObject)
    {
        *ppObject = NULL;
        return E_NOINTERFACE;
    }
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release()
    {
        ULONG refs = --m_nRefs;

        if (refs == 0)
            delete this;
        return refs;
    }
    virtual const char *GetName() { return m_szName; }
    // The iterator is the index of the next class.
    virtual const sScrClassDesc *GetFirstClass(tScrIter *pIter)
    {
        *pIter = (tScrIter)0;
        return GetNextClass(pIter);
    }
    virtual const sScrClassDesc *GetNextClass(tScrIter *pIter)
    {
        long index = (long)*pIter;

        if (index >= (long)(sizeof(kClasses) / sizeof(kClasses[0])))
            return NULL;
        *pIter = (tScrIter)(index + 1);
        return &kClasses[index];
    }
    virtual void EndClassIter(tScrIter *pIter) { *pIter = NULL; }

private:
    char m_szName[64];
    ULONG m_nRefs;
};

static char s_szInitName[64];

static BOOL TestModuleInit(const char *pszName, IScriptMan *, tScriptPrintFunc, IUnknown *, IScriptModule **ppModule)
{
    snprintf(s_szInitName, sizeof(s_szInitName), "%s", pszName);
    *ppModule = new cTestModule(pszName);
    return TRUE;
}

// ---------------------------------------------------------------------
// Memory IO for SaveLoad.

struct sMemIO {
    uchar data[4096];
    uint size;
    uint pos;
};

static int MemWrite(void *context, void *p, uint size)
{
    sMemIO *io = (sMemIO *)context;

    if (io->size + size > sizeof(io->data))
        return 0;
    memcpy(io->data + io->size, p, size);
    io->size += size;
    return (int)size;
}

static int MemRead(void *context, void *p, uint size)
{
    sMemIO *io = (sMemIO *)context;

    if (io->pos + size > io->size)
        return 0;
    memcpy(p, io->data + io->pos, size);
    io->pos += size;
    return (int)size;
}

static uint LE32(const uchar *p)
{
    return (uint)p[0] | ((uint)p[1] << 8) | ((uint)p[2] << 16) | ((uint)p[3] << 24);
}

// ---------------------------------------------------------------------

static void Clear()
{
    s_Log[0] = 0;
}

static BOOL Logged(const char *text)
{
    return strstr(s_Log, text) != NULL;
}

static void TestModulesAndClasses(IScriptMan *sm)
{
    tScrIter iter;
    const sScrClassDesc *desc;
    int n = 0;

    CHECK(sm->AddModule("") == E_FAIL);
    CHECK(sm->AddModule("missing") == E_FAIL);
    CHECK(sm->AddModule("c:\\thief\\TestMod.osm") == S_OK);
    CHECK(strcmp(s_szInitName, "TestMod.osm") == 0);
    CHECK(s_nLiveModules == 1);
    // A second add replaces the module.
    CHECK(sm->AddModule("testmod") == S_OK);
    CHECK(s_nLiveModules == 1);
    CHECK(sm->GetClass("alpha") == &kClasses[0]);
    CHECK(sm->GetClass("BETA") == &kClasses[1]);
    CHECK(sm->GetClass("Gamma") == NULL);
    for (desc = sm->GetFirstClass(&iter); desc != NULL; desc = sm->GetNextClass(&iter))
        ++n;
    sm->EndClassIter(&iter);
    CHECK(n == 2 && iter == NULL);
}

static void TestServices(IScriptMan *sm)
{
    static const GUID kMissing = { 0x12345, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } };
    IUnknown *service = sm->GetService(&kMissing);
    IUnknown *null = sm->GetService(&IID_INullScriptService);

    CHECK(service != NULL && service == null);
    if (service != NULL)
        service->Release();
    if (null != NULL)
        null->Release();
}

static void TestObjectsAndMessages(IScriptMan *sm)
{
    const char *both[] = { "Alpha", "Beta" };
    const char *betaAndMissing[] = { "Beta", "Nope" };
    cMultiParm reply, none;

    // Scripts exist from SetObjScripts; BeginScript waits for BeginScripts.
    Clear();
    CHECK(sm->SetObjScripts(5, both, 2) == S_OK);
    CHECK(sm->SetObjScripts(6, betaAndMissing, 2) == S_FALSE);
    CHECK(s_nLiveScripts == 3);
    CHECK(s_Log[0] == 0);
    CHECK(sm->WantsMessage(5, "Ping") && sm->WantsMessage(6, "Ping") && !sm->WantsMessage(7, "Ping"));
    CHECK(sm->BeginScripts() == S_OK);
    CHECK(sm->BeginScripts() == S_FALSE);
    CHECK(Logged("Alpha@5:BeginScript Beta@5:BeginScript "));
    CHECK(Logged("Beta@6:BeginScript "));
    printf("  begin: %s\n", s_Log);

    // Send: list order, the reply, the sent flag, the time.
    Clear();
    s_Time = 1000;
    reply = sm->SendMessage2(1, 5, "Ping", cMultiParm(41), none, none);
    CHECK(strcmp(s_Log, "Alpha@5:Ping Beta@5:Ping ") == 0);
    CHECK(reply.type == kMT_Int && (int)reply == 42);
    {
        sScrMsg *msg = new sScrMsg(5, "Block");
        HRESULT result;

        Clear();
        result = sm->SendMessage(msg, NULL);
        CHECK(result == S_OK);
        CHECK(strcmp(s_Log, "Alpha@5:Block ") == 0);
        CHECK((msg->flags & kSMF_MsgSent) != 0 && msg->time == 1000);
        msg->Release();
    }
    // A failing script makes the send E_FAIL.
    {
        sScrMsg *msg = new sScrMsg(6, "Fail");

        CHECK(sm->SendMessage(msg, NULL) == E_FAIL);
        msg->Release();
    }
    // To every object.
    Clear();
    sm->SendMessage2(0, kScrObjIDAll, "Hello", none, none, none);
    CHECK(Logged("Alpha@5:Hello Beta@5:Hello ") && Logged("Beta@6:Hello "));

    // Posted messages wait for the pump.
    Clear();
    sm->PostMessage2(0, 6, "Post", cMultiParm("text"), none, none);
    CHECK(s_Log[0] == 0);
    sm->PumpMessages();
    CHECK(strcmp(s_Log, "Beta@6:Post(text) ") == 0);
    Clear();
    sm->PumpMessages();
    CHECK(s_Log[0] == 0);

    // Timed: one shot after 100 ms, periodic every 50 ms, killed.
    {
        tScrTimer once, every;

        s_Time = 1000;
        once = sm->SetTimedMessage2(5, "once", 100, kSTM_OneShot, cMultiParm(7));
        every = sm->SetTimedMessage2(6, "every", 50, kSTM_Periodic, cMultiParm(8));
        CHECK(once != NULL && every != NULL && once != every);
        Clear();
        s_Time = 1049;
        sm->PumpMessages();
        CHECK(s_Log[0] == 0);
        s_Time = 1050;
        sm->PumpMessages();
        CHECK(strcmp(s_Log, "Beta@6:Timer(every,8) ") == 0);
        Clear();
        s_Time = 1100;
        sm->PumpMessages();
        // Newest first.
        CHECK(strcmp(s_Log, "Beta@6:Timer(every,8) Alpha@5:Timer(once,7) Beta@5:Timer(once,7) ") == 0);
        printf("  timers: %s\n", s_Log);
        Clear();
        s_Time = 1300;
        sm->PumpMessages();
        CHECK(strcmp(s_Log, "Beta@6:Timer(every,8) ") == 0);
        sm->KillTimedMessage(every);
        sm->KillTimedMessage(once); // already gone
        Clear();
        s_Time = 1400;
        sm->PumpMessages();
        CHECK(s_Log[0] == 0);
    }
}

static void TestDeferred(IScriptMan *sm)
{
    const char *beta[] = { "Beta" };

    sm->SetObjScripts(7, beta, 1);
    Clear();
    sm->SendMessage2(0, 7, "Forget", cMultiParm(), cMultiParm(), cMultiParm());
    // ForgetObj from within the object's message waits until the send
    // returns; then EndScript and the object is gone.
    CHECK(strcmp(s_Log, "Beta@7:Forget [wants 1] Beta@7:EndScript ") == 0);
    CHECK(!sm->WantsMessage(7, "x"));
    printf("  deferred: %s\n", s_Log);
}

static void TestScriptData(IScriptMan *sm)
{
    sScrDatumTag count = { 5, "Alpha", "count" };
    sScrDatumTag other = { 5, "Beta", "count" };
    sScrDatumTag name = { 6, "Beta", "name" };
    cMultiParm value, three(3), text("hello");

    CHECK(!sm->IsScriptDataSet(&count));
    CHECK(sm->GetScriptData(&count, &value) == S_FALSE);
    CHECK(sm->SetScriptData(&count, &three) == S_OK);
    CHECK(sm->SetScriptData(&name, &text) == S_OK);
    CHECK(sm->IsScriptDataSet(&count) && !sm->IsScriptDataSet(&other));
    CHECK(sm->GetScriptData(&count, &value) == S_OK && value.type == kMT_Int && (int)value == 3);
    CHECK(sm->GetScriptData(&name, &value) == S_OK && value.type == kMT_String && strcmp(value, "hello") == 0);
    three = 4;
    sm->SetScriptData(&count, &three);
    CHECK(sm->GetScriptData(&count, &value) == S_OK && (int)value == 4);
    CHECK(sm->ClearScriptData(&count, &value) == S_OK && (int)value == 4);
    CHECK(!sm->IsScriptDataSet(&count));
    CHECK(sm->ClearScriptData(&count, &value) == S_FALSE);
}

// Changing an object's scripts: a class it keeps gets no second
// BeginScript, a class it loses gets EndScript and loses its data.
static void TestChangeScripts(IScriptMan *sm)
{
    const char *beta[] = { "Beta" };
    const char *both[] = { "Alpha", "Beta" };
    sScrDatumTag alphaData = { 5, "Alpha", "x" };
    sScrDatumTag betaData = { 5, "Beta", "x" };
    cMultiParm one(1);

    sm->SetScriptData(&alphaData, &one);
    sm->SetScriptData(&betaData, &one);
    Clear();
    CHECK(sm->SetObjScripts(5, beta, 1) == S_OK);
    CHECK(strcmp(s_Log, "Alpha@5:EndScript ") == 0);
    CHECK(!sm->IsScriptDataSet(&alphaData) && sm->IsScriptDataSet(&betaData));
    Clear();
    sm->SetObjScripts(5, both, 2);
    CHECK(strcmp(s_Log, "Alpha@5:BeginScript ") == 0);
    sm->ClearScriptData(&betaData, &one);
}

static void TestSaveLoad(IScriptMan *sm)
{
    static sMemIO io1, io2;
    sScrDatumTag intTag = { 5, "Alpha", "count" };
    sScrDatumTag strTag = { 6, "Beta", "name" };
    sScrDatumTag vecTag = { 6, "Beta", "where" };
    mxs_vector where = { 1.5f, -2.0f, 3.25f };
    cMultiParm nine(9), vec(where), value, none;
    const char *both[] = { "Alpha", "Beta" };
    const char *betaAndMissing[] = { "Beta", "Nope" };
    uint prefix;

    sm->SetScriptData(&intTag, &nine);
    sm->SetScriptData(&vecTag, &vec);
    // strTag "hello" is still set from TestScriptData.
    s_Time = 2000;
    sm->PostMessage2(3, 6, "Post", cMultiParm("saved"), cMultiParm(2.5f), vec);
    sm->SetTimedMessage2(5, "later", 300, kSTM_OneShot, cMultiParm(11));

    memset(&io1, 0, sizeof(io1));
    CHECK(sm->SaveLoad(MemWrite, &io1, FALSE) == S_OK);
    printf("  saved %u bytes\n", io1.size);
    // The posted message: count 1, the type name in 32 bytes, version 1,
    // from 3, to 6, "Post", time 0 (not sent yet), flags 0, data string.
    CHECK(LE32(io1.data) == 1);
    CHECK(strcmp((const char *)io1.data + 4, "sScrMsg") == 0);
    CHECK(LE32(io1.data + 36) == 1 && LE32(io1.data + 40) == 3 && LE32(io1.data + 44) == 6);
    CHECK(LE32(io1.data + 48) == 4 && memcmp(io1.data + 52, "Post", 4) == 0);
    CHECK(LE32(io1.data + 56) == 0 && LE32(io1.data + 60) == 0);
    CHECK(LE32(io1.data + 64) == kMT_String && LE32(io1.data + 68) == 5 && memcmp(io1.data + 72, "saved", 5) == 0);
    CHECK(LE32(io1.data + 77) == kMT_Float && LE32(io1.data + 81) == 0x40200000);
    CHECK(LE32(io1.data + 85) == kMT_Vector && LE32(io1.data + 89) == 0x3FC00000);
    // The timed message: count 1, nextTime 2300, period 0, then the
    // sScrTimerMsg.
    CHECK(LE32(io1.data + 101) == 1 && LE32(io1.data + 105) == 2300 && LE32(io1.data + 109) == 0);
    CHECK(strcmp((const char *)io1.data + 113, "sScrTimerMsg") == 0);
    // The end: one uninitialized script (6 "Nope", no class loaded),
    // then "send BeginScript" TRUE.
    CHECK(LE32(io1.data + io1.size - 4) == 1);
    CHECK(LE32(io1.data + io1.size - 4 - 4 - 32 - 4) == 1);
    CHECK(strcmp((const char *)io1.data + io1.size - 4 - 4 - 32, "Nope") == 0);
    CHECK(LE32(io1.data + io1.size - 8) == 6);
    prefix = io1.size - (4 + 36 + 4);

    // Load into the same manager: all objects are forgotten first (their
    // EndScripts go out), the state comes back.
    Clear();
    io1.pos = 0;
    CHECK(sm->SaveLoad(MemRead, &io1, TRUE) == S_OK);
    CHECK(io1.pos == io1.size);
    CHECK(!sm->WantsMessage(5, "x") && !sm->WantsMessage(6, "x"));
    CHECK(Logged("Alpha@5:EndScript") && Logged("Beta@6:EndScript"));
    CHECK(sm->GetScriptData(&intTag, &value) == S_OK && (int)value == 9);
    CHECK(sm->GetScriptData(&strTag, &value) == S_OK && strcmp(value, "hello") == 0);
    CHECK(sm->GetScriptData(&vecTag, &value) == S_OK && value.type == kMT_Vector && value.pVec->x == 1.5f &&
          value.pVec->y == -2.0f && value.pVec->z == 3.25f);
    // "send BeginScript" came back TRUE.
    CHECK(sm->BeginScripts() == S_FALSE);

    // Saved again before anything changes: the same bytes but for the
    // uninitialized scripts (no objects now).
    memset(&io2, 0, sizeof(io2));
    sm->SaveLoad(MemWrite, &io2, FALSE);
    CHECK(io2.size == prefix + 8);
    CHECK(memcmp(io1.data, io2.data, prefix) == 0);
    CHECK(LE32(io2.data + prefix) == 0 && LE32(io2.data + prefix + 4) == 1);

    // After the load the game gives the objects their scripts again; until
    // PostLoad they get no BeginScript (1.37's filter stays empty).
    Clear();
    sm->SetObjScripts(5, both, 2);
    sm->SetObjScripts(6, betaAndMissing, 2);
    CHECK(s_Log[0] == 0);
    sm->PostLoad();

    // The loaded posted and timed messages are delivered.
    Clear();
    s_Time = 2300;
    sm->PumpMessages();
    CHECK(Logged("Alpha@5:Timer(later,11) Beta@5:Timer(later,11) "));
    CHECK(Logged("Beta@6:Post(saved) "));
    printf("  after load: %s\n", s_Log);
    // The timer IDs continue after the loaded ones.
    {
        tScrTimer timer = sm->SetTimedMessage2(5, "next", 10, kSTM_OneShot, none);

        CHECK((ulong)timer > 1);
        sm->KillTimedMessage(timer);
    }
}

static void TestTrace(IScriptMan *sm)
{
    tScrIter iter;
    char ping[] = "Ping";

    CHECK(sm->GetTraceLineMask() == 1);
    CHECK(sm->AddTrace(5, ping, kSpew, 0) == S_OK);
    CHECK(sm->AddTrace(5, ping, kSpew, 0) == S_FALSE);
    {
        const cScrTrace *trace = sm->GetFirstTrace(&iter);

        CHECK(trace != NULL && strcmp(trace->m_Combo, "Ping:5") == 0 && trace->m_TraceAction == kSpew);
        CHECK(sm->GetNextTrace(&iter) == NULL);
        sm->EndTraceIter(&iter);
    }
    sm->SetTraceLine(3, TRUE);
    CHECK(sm->GetTraceLine(3) && sm->GetTraceLineMask() == 9);
    sm->SetTraceLine(3, FALSE);
    CHECK(sm->RemoveTrace(5, ping) == S_OK && sm->RemoveTrace(5, ping) == S_FALSE);
}

int main()
{
    IAggregate *aggregate;
    IScriptMan *sm;

    CHECK(ScriptModuleRegister("testmod", TestModuleInit));

    CHECK(AppAggregateCreate(&IID_IAggregate) == S_OK);
    aggregate = AppGetObj(IAggregate);
    CHECK(_ScriptManCreate(&IID_IScriptMan, NULL, aggregate, TimeFunc, printf) == S_OK);
    aggregate->Init();
    aggregate->Release();
    sm = AppGetObj(IScriptMan);
    CHECK(sm != NULL);
    if (sm == NULL)
        return 1;
    s_pScriptMan = sm;

    CHECK(sm->GameInit() == S_OK);
    TestServices(sm);
    TestModulesAndClasses(sm);
    TestObjectsAndMessages(sm);
    TestDeferred(sm);
    TestScriptData(sm);
    TestChangeScripts(sm);
    TestSaveLoad(sm);
    TestTrace(sm);

    Clear();
    CHECK(sm->EndScripts() == S_OK);
    CHECK(Logged("Alpha@5:EndScript Beta@5:EndScript ") && Logged("Beta@6:EndScript "));
    CHECK(sm->ForgetAllObjs() == S_OK);
    CHECK(sm->GameEnd() == S_OK);
    CHECK(s_nLiveScripts == 0);
    CHECK(s_nLiveModules == 0);
    sm->Release();
    AppOnExit();
    ScriptModuleRegistryClear();

    CHECK(s_nCritical == 0);
    if (s_nFailures != 0) {
        printf("script_test: %d failures\n", s_nFailures);
        return 1;
    }
    printf("script_test: all passed\n");
    return 0;
}
