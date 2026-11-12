// Thief PPC host test: the loop dispatcher (Tech/darkloop) and
// Dark/dispatch.cpp against the behaviour read from Dromed.exe 1.37:
// clients sorted by priority (MSVC qsort order) and constraints, the
// base mode's clients in every dispatcher, mode push/resume/end with
// their transition messages, the posted-message queue, minor modes,
// unwinding, and DispatchMsg before and during Go.
//
//   tools/host_run.sh --build-only
//   g++ -m32 -g -std=gnu++98 -iquote retro68/Tech/darkloop -iquote retro68/Tech/comtools \
//       -iquote retro68/Tech/cpptools -iquote retro68/Tech/lg -iquote retro68/Tech/appcore \
//       -iquote retro68/Dark -iquote retro68/Platform -idirafter retro68/Platform/win32-include \
//       tests/host/loop_test.cpp .host-out/obj/Tech_darkloop_*.o .host-out/obj/Dark_dispatch.cpp.o \
//       .host-out/obj/Tech_timer_tmwin32.c.o .host-out/obj/Tech_comtools_*.o \
//       .host-out/obj/Tech_cpptools_*.o .host-out/obj/Tech_lg_appagg.cpp.o \
//       .host-out/obj/Tech_lg_hashfns.cpp.o .host-out/obj/Tech_lg_lglog.cpp.o \
//       .host-out/obj/Tech_appcore_appcore.cpp.o .host-out/obj/Platform_msvc_qsort.c.o \
//       -o loop_test && ./loop_test

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aggmemb.h"
#include "appagg.h"
#include "appcore.h"
#include "dispatch.h"
#include "loopapi.h"
#include "app_stubs.h"

extern "C" void ThiefLog(const char *, ...) {}
extern "C" DWORD timeGetTime(void)
{
    static DWORD s_Time;
    return s_Time += 10;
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

DEFINE_LG_GUID(LOOPID_TestA, 0x1001);
DEFINE_LG_GUID(LOOPID_TestB, 0x1002);
DEFINE_LG_GUID(LOOPID_TestC, 0x1003);
DEFINE_LG_GUID(LOOPID_TestD, 0x1004);
DEFINE_LG_GUID(LOOPMODE_One, 0x1101);
DEFINE_LG_GUID(LOOPMODE_Two, 0x1102);
DEFINE_LG_GUID(LOOPMODE_Sub, 0x1103);
DEFINE_LG_GUID(LOOPMODE_Base, 0x1104);
DEFINE_LG_GUID(LOOPMODE_Three, 0x1105);

static char s_Log[1024];
static int s_Step;
static int s_nLoads;

static void Note(char who, const char *what)
{
    size_t n = strlen(s_Log);
    snprintf(s_Log + n, sizeof(s_Log) - n, "%c%s ", who, what);
}

static ILoop *Loop()
{
    ILoop *loop = AppGetObj(ILoop);
    loop->Release(); // the aggregate holds it
    return loop;
}

// Scripts that A runs on its normal frames, one step per frame.
typedef void (*tScript)(int step);
static tScript s_pScript;

static eLoopMessageResult Receive(void *context, eLoopMessage message, tLoopMessageData data)
{
    const sLoopClientDesc *desc = (const sLoopClientDesc *)context;
    char who = desc->szName[0];
    char text[16];

    switch (message) {
    case kMsgStart: Note(who, "S"); break;
    case kMsgEnd: Note(who, "E"); break;
    case kMsgEnterMode: Note(who, "n"); break;
    case kMsgExitMode: Note(who, "x"); break;
    case kMsgSuspendMode: Note(who, "s"); break;
    case kMsgResumeMode: Note(who, "r"); break;
    case kMsgNormalFrame: Note(who, "f"); break;
    case kMsgPauseFrame: Note(who, "p"); break;
    case kMsgLoad:
        Note(who, "L");
        s_nLoads += (int)(long)data;
        break;
    case kMsgMinorModeChange:
        snprintf(text, sizeof(text), "m%d", (int)(long)data);
        Note(who, text);
        break;
    default: Note(who, "?"); break;
    }
    if (who == 'A' && message == kMsgNormalFrame && s_pScript != NULL)
        s_pScript(s_Step++);
    return kLoopDispatchContinue;
}

static ILoopClient *MakeClient(const sLoopClientDesc *desc, tLoopClientData)
{
    return CreateSimpleLoopClient(Receive, (void *)desc, desc);
}

#define kModeMsgs (kMsgEnterMode | kMsgExitMode | kMsgSuspendMode | kMsgResumeMode)

static sLoopClientDesc s_DescA = { &LOOPID_TestA, "A", 2,
                                   kMsgStart | kMsgEnd | kModeMsgs | kMsgNormalFrame | kMsgPauseFrame |
                                       kMsgMinorModeChange,
                                   kLCF_Callback, { MakeClient }, { 0, 0, 0, 0 }, { { { 0, NULL }, 0 } } };
static sLoopClientDesc s_DescB = { &LOOPID_TestB, "B", 1, kModeMsgs | kMsgNormalFrame | kMsgPauseFrame,
                                   kLCF_Callback, { MakeClient }, { 0, 0, 0, 0 }, { { { 0, NULL }, 0 } } };
// C must come before A on frames only (same priority).
static sLoopClientDesc s_DescC = { &LOOPID_TestC, "C", 2, kMsgEnterMode | kMsgNormalFrame | kMsgPauseFrame,
                                   kLCF_Callback, { MakeClient }, { 0, 0, 0, 0 },
                                   { { { kConstrainBefore, &LOOPID_TestA }, kMsgNormalFrame | kMsgPauseFrame },
                                     { { 0, NULL }, 0 } } };
static sLoopClientDesc s_DescD = { &LOOPID_TestD, "D", 0, kMsgLoad, kLCF_Callback, { MakeClient },
                                   { 0, 0, 0, 0 }, { { { 0, NULL }, 0 } } };

static void AddMode(ILoopManager *manager, tLoopModeID *id, const char *name, tLoopClientID **ids, uint count)
{
    sLoopModeDesc desc;

    memset(&desc, 0, sizeof(desc));
    desc.name.pID = id;
    strncpy(desc.name.szName, name, sizeof(desc.name.szName) - 1);
    desc.ppClientIDs = ids;
    desc.nClients = count;
    CHECK(manager->AddMode(&desc) == S_OK);
}

static void Setup()
{
    static tLoopClientID *kOne[] = { &LOOPID_TestA, &LOOPID_TestB, &LOOPID_TestC };
    static tLoopClientID *kTwo[] = { &LOOPID_TestB, &GUID_NULL, &LOOPMODE_Sub };
    static tLoopClientID *kSub[] = { &LOOPID_TestA };
    static tLoopClientID *kBase[] = { &LOOPID_TestD };
    static tLoopClientID *kThree[] = { &LOOPID_TestA };
    static const sLoopClientDesc *kDescs[] = { &s_DescA, &s_DescB, &s_DescC, &s_DescD, NULL };
    ILoopManager *manager;
    ILoopClientFactory *factory;
    IAggregate *aggregate;
    tLoopClientCookie cookie;

    CHECK(AppAggregateCreate(&IID_IAggregate) == S_OK);
    aggregate = AppGetObj(IAggregate);
    CHECK(LoopManagerCreate(&IID_ILoopManager, NULL, aggregate, 16) == S_OK);
    aggregate->Init();
    aggregate->Release();

    manager = AppGetObj(ILoopManager);
    CHECK(manager != NULL);
    factory = CreateLoopFactory(kDescs);
    CHECK(manager->AddClientFactory(factory, &cookie) == S_OK);
    factory->Release();
    AddMode(manager, &LOOPMODE_One, "One", kOne, 3);
    AddMode(manager, &LOOPMODE_Two, "Two", kTwo, 3);
    AddMode(manager, &LOOPMODE_Sub, "Sub", kSub, 1);
    AddMode(manager, &LOOPMODE_Base, "Base", kBase, 1);
    AddMode(manager, &LOOPMODE_Three, "Three", kThree, 1);
    AddMode(manager, &LOOPID_AllClients, "AllClients", kOne, 3);
    CHECK(manager->SetBaseMode(&LOOPMODE_Base) == S_OK);
    manager->Release();
}

static void PushScript(int step)
{
    static sLoopInstantiator two = { &LOOPMODE_Two, 0, NULL };

    switch (step) {
    case 0: // in One: push Two
        CHECK(Loop()->ChangeMode(kLoopModePush, &two) == S_OK);
        break;
    case 1: // in Two (A from the sub mode): back to One
        CHECK(Loop()->EndMode(0) == S_OK);
        break;
    case 2: // in One again: a queued load, a minor mode
        CHECK(Loop()->PostMessage(kMsgLoad, (tLoopMessageData)100, kDispatchForward) == S_OK);
        CHECK(Loop()->ChangeMinorMode(5) == S_OK);
        CHECK(Loop()->ChangeMinorMode(0) == S_FALSE); // the frame's own
        CHECK(Loop()->ChangeMinorMode(5) == S_OK);
        break;
    default:
        CHECK(Loop()->EndAllModes(42) == S_OK);
        break;
    }
}

static void TestPushResume()
{
    sLoopInstantiator one = { &LOOPMODE_One, 0, NULL };

    // Before Go: the base mode's dispatcher (D only).
    s_Log[0] = 0;
    DispatchInit();
    DispatchMsg(kMsgLoad, (tLoopMessageData)1);
    CHECK(strcmp(s_Log, "DL ") == 0);

    s_Log[0] = 0;
    s_Step = 0;
    s_pScript = PushScript;
    CHECK(Loop()->Go(&one) == 42);
    printf("  push: %s\n", s_Log);
    // Enter: B (1) before A and C (2), shortsort order C A; frames: C
    // before A by constraint; exit/suspend in reverse.
    CHECK(strcmp(s_Log, "AS Bn Cn An Am0 Bf Cf Af AS As Bs Bn An Am0 Bf Af Ax Bx AE Br Ar Am0 Bf Cf Af DL "
                        "Am5 Bf Cf Af Ax Bx AE ") == 0);
    CHECK(s_nLoads == 101);
    // 1.37 keeps the paused bit after a mode change's unpause request.
    CHECK(Loop()->IsPaused());
    CHECK(Loop()->GetCurrentDispatch() == NULL);

    // After Go: the private dispatcher again.
    s_Log[0] = 0;
    DispatchMsg(kMsgLoad, (tLoopMessageData)1);
    CHECK(strcmp(s_Log, "DL ") == 0);

    // All clients of a mode, by a dispatcher made for the message.
    s_pScript = NULL;
    s_Log[0] = 0;
    DispatchMsgAllClients(kMsgNormalFrame, NULL, kDispatchReverse);
    CHECK(strcmp(s_Log, "AS Af Cf Bf AE ") == 0);
}

static void UnwindScript(int step)
{
    static sLoopInstantiator two = { &LOOPMODE_Two, 0, NULL };
    static sLoopInstantiator three = { &LOOPMODE_Three, 7, NULL };
    static sLoopInstantiator one = { &LOOPMODE_One, 3, NULL };

    switch (step) {
    case 0: // One -> push Two
        Loop()->ChangeMode(kLoopModePush, &two);
        break;
    case 1: // Two -> push Three
        Loop()->ChangeMode(kLoopModePush, &three);
        break;
    case 2: // Three -> unwind to One: Two ends, One resumes
        Loop()->ChangeMode(kLoopModeUnwindTo, &one);
        break;
    case 3: // Pause: the next frame is a pause frame
        Loop()->Pause(TRUE);
        break;
    default:
        Loop()->EndAllModes(7);
        break;
    }
}

static void TestUnwind()
{
    sLoopInstantiator one = { &LOOPMODE_One, 1, NULL };

    s_Log[0] = 0;
    s_Step = 0;
    s_pScript = UnwindScript;
    CHECK(Loop()->Go(&one) == 7);
    printf("  unwind: %s\n", s_Log);
    // Unwinding exits Two (on the stack) at once; Three exits after the
    // frame; One resumes with its own minor mode (1). The Pause request
    // after the unwind is lost: the paused bit is still set (1.37).
    CHECK(strcmp(s_Log, "AS Bn Cn An Am1 Bf Cf Af AS As Bs Bn An Am0 Bf Af AS As Bs An Am7 Af Ax Bx AE Ax AE "
                        "Br Ar Am1 Bf Cf Af Bf Cf Af Ax Bx AE ") == 0);
}

static void TestMessageNames()
{
    CHECK(strcmp(LoopGetMessageName(kMsgNull), "kMsgNull") == 0);
    CHECK(strcmp(LoopGetMessageName(kMsgStart), "kMsgStart") == 0);
    CHECK(strcmp(LoopGetMessageName(kMsgEnterMode), "kMsgEnterMode") == 0);
    CHECK(strcmp(LoopGetMessageName(kMsgLoad), "kMsgLoad") == 0);
    CHECK(strcmp(LoopGetMessageName((eLoopMessage)0x80000000), "kMsgApp8") == 0);
}

int main()
{
    Setup();
    TestMessageNames();
    TestPushResume();
    TestUnwind();
    DispatchShutdown();
    AppOnExit();
    CHECK(s_nCritical == 0);
    printf("%s (%d failures)\n", s_nFailures == 0 ? "PASS" : "FAIL", s_nFailures);
    return s_nFailures != 0;
}
