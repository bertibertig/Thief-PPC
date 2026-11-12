// Thief PPC host test: the comtools aggregate (Tech/comtools/genagg.cpp,
// pguidset.cpp, interset.cpp; Tech/lg/appagg.cpp; Tech/appcore) and the
// CRT qsort (Platform/msvc_qsort.c) against the behaviour read from
// Dromed.exe: members found by interface ID, the aggregate counting the
// references, controls sorted by priority (MSVC qsort order for equal
// ones) and reordered by constraints, Connect/PostConnect/Init in order,
// End/Disconnect in reverse.
//
//   tools/host_run.sh --build-only
//   g++ -m32 -g -std=gnu++98 -iquote retro68/Tech/comtools -iquote retro68/Tech/cpptools \
//       -iquote retro68/Tech/lg -iquote retro68/Tech/appcore -iquote retro68/Platform \
//       -idirafter retro68/Platform/win32-include tests/host/comtools_test.cpp \
//       .host-out/obj/Tech_comtools_*.o .host-out/obj/Tech_cpptools_*.o \
//       .host-out/obj/Tech_lg_appagg.cpp.o .host-out/obj/Tech_lg_hashfns.cpp.o \
//       .host-out/obj/Tech_lg_lglog.cpp.o .host-out/obj/Tech_appcore_appcore.cpp.o \
//       .host-out/obj/Platform_msvc_qsort.c.o -o comtools_test && ./comtools_test

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aggmemb.h"
#include "appagg.h"
#include "appcore.h"
#include "app_stubs.h"

extern "C" void ThiefLog(const char *, ...) {}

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

DEFINE_LG_GUID(IID_ITestA, 0x1001);
DEFINE_LG_GUID(IID_ITestB, 0x1002);
DEFINE_LG_GUID(IID_ITestC, 0x1003);
DEFINE_LG_GUID(IID_ITestD, 0x1004);
DEFINE_LG_GUID(IID_ITestMissing, 0x1005);

static char s_Log[256];

static void Note(const char *event, char who)
{
    size_t n = strlen(s_Log);
    snprintf(s_Log + n, sizeof(s_Log) - n, "%s%c ", event, who);
}

// A member: its interface hands reference counting to the aggregate; the
// control is a separate object, as the engine's systems do it.
struct cMember : public IUnknown {
    cMember(char name) : m_Name(name), m_pOuter(NULL) {}

    virtual HRESULT QueryInterface(REFIID id, void **object) { return m_pOuter->QueryInterface(id, object); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    char m_Name;
    IUnknown *m_pOuter;
};

static HRESULT Connect(void *p) { Note("c", ((cMember *)p)->m_Name); return S_OK; }
static HRESULT PostConnect(void *p) { Note("p", ((cMember *)p)->m_Name); return S_OK; }
static HRESULT Init(void *p) { Note("i", ((cMember *)p)->m_Name); return S_OK; }
static HRESULT End(void *p) { Note("e", ((cMember *)p)->m_Name); return S_OK; }
static HRESULT Disconnect(void *p) { Note("d", ((cMember *)p)->m_Name); return S_OK; }
static HRESULT ReleaseMember(void *p) { Note("r", ((cMember *)p)->m_Name); return S_OK; }

static void AddMember(IUnknown *outer, cMember *member, const GUID *id, int priority,
                      const sRelativeConstraint *constraints)
{
    sAggAddInfo info;

    member->m_pOuter = outer;
    info.pID = id;
    info.pszName = "member";
    info.pAggregated = member;
    info.pControl = CreateComplexAggregateControl(member, ReleaseMember, Connect, PostConnect, Init, End,
                                                  Disconnect);
    info.controlPriority = priority;
    info.pControlConstraints = constraints;
    AddToAggregate(outer, &info, 1);
    info.pControl->Release();
}

static int CompareInt(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

// Keys with payload: equal keys must come out in MSVC's order. The
// expected order was worked out by hand from qsort.c's algorithm.
struct sPair {
    int key, tag;
};
static int ComparePair(const void *a, const void *b)
{
    return ((const sPair *)a)->key - ((const sPair *)b)->key;
}

static void TestQSort()
{
    int values[40], i;
    sPair pairs[4] = { { 1, 0 }, { 1, 1 }, { 0, 2 }, { 1, 3 } };

    for (i = 0; i < 40; ++i)
        values[i] = (i * 17 + 5) % 23;
    MsvcQSort(values, 40, sizeof(int), CompareInt);
    for (i = 1; i < 40; ++i)
        CHECK(values[i - 1] <= values[i]);

    // shortsort: the first largest goes to the end each pass:
    // [1a 1b 0 1d] -> max 1a to the end: [1d 1b 0 1a] -> max 1d: [0 1b 1d 1a]
    // -> max 0 vs 1b: 1b stays: [0 1b 1d 1a].
    MsvcQSort(pairs, 4, sizeof(sPair), ComparePair);
    CHECK(pairs[0].tag == 2 && pairs[1].tag == 1 && pairs[2].tag == 3 && pairs[3].tag == 0);
}

static void TestAggregate()
{
    static const sRelativeConstraint kABeforeB[] = { { kConstrainBefore, &IID_ITestB }, { 0, NULL } };
    static const sRelativeConstraint kCAfterD[] = { { kConstrainAfter, &IID_ITestD }, { 0, NULL } };
    cMember a('A'), b('B'), c('C'), d('D');
    IUnknown *found;
    IAggregate *aggregate;

    CHECK(AppAggregateCreate(&IID_IAggregate) == S_OK);
    aggregate = AppGetObj(IAggregate);
    CHECK(aggregate != NULL);

    // A and B share priority 2, C and D priority 1. The sort gives
    // D C B A (shortsort); the constraint A before B swaps those two, C
    // after D already holds.
    AddMember(aggregate, &a, &IID_ITestA, 2, kABeforeB);
    AddMember(aggregate, &b, &IID_ITestB, 2, NULL);
    AddMember(aggregate, &c, &IID_ITestC, 1, kCAfterD);
    AddMember(aggregate, &d, &IID_ITestD, 1, NULL);
    aggregate->Release();

    found = (IUnknown *)AppGetAggregated(&IID_ITestC);
    CHECK(found == &c);
    if (found != NULL)
        found->Release();
    CHECK(AppGetAggregated(&IID_ITestMissing) == NULL);

    s_Log[0] = 0;
    aggregate = AppGetObj(IAggregate);
    aggregate->Init();
    CHECK(strcmp(s_Log, "cD cC cA cB pD pC pA pB iD iC iA iB ") == 0);
    printf("  init: %s\n", s_Log);
    aggregate->Release();

    s_Log[0] = 0;
    AppOnExit();
    CHECK(strcmp(s_Log, "eB eA eC eD dB dA dC dD rB rA rC rD ") == 0);
    printf("  exit: %s\n", s_Log);
}

int main()
{
    TestQSort();
    TestAggregate();
    CHECK(s_nCritical == 0);
    printf("%s (%d failures)\n", s_nFailures == 0 ? "PASS" : "FAIL", s_nFailures);
    return s_nFailures != 0;
}
