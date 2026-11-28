// Thief PPC: src\framewrk\loopapp.c (Dromed.exe module loopapp.obj), the
// loop's application member ("LoopApp", after the loop manager): its init
// gives the loop manager the engine's client descriptions and the modes,
// with the base mode as the loop's base, and the loop diagnostics from
// the config (looptrack, looptime, loopchk, dispatch_noise).
//
// Left out: the editor's clients and modes (EditGeom, Editor client,
// Brush List, Edit mode) and the debug mode (Test Client and the screen
// manager). The descriptions of clients that are not reconstructed yet
// are missing too; their IDs stay in the modes (loopids.h).

#include "loopids.h"

#include <stdio.h>
#include <string.h>

#include "aggmemb.h"
#include "appagg.h"
#include "config.h"
#include "dispatch.h"
#include "filevar.h"
#include "loopapi.h"
#include "objloop.h"
#include "quesloop.h"
#include "roomloop.h"
#include "simtime.h"

DEFINE_LG_GUID(IID_LoopApp, 0x341);

static tLoopClientCookie s_FactoryCookie; // 0x007B4CD8

// 0x006A7CA0
static const sLoopClientDesc *s_ClientDescs[] = {
    &ScrnManClientDesc,
    &UILoopClientDesc,
    &GameLoopClientDesc,
    &BaseLoopClientDesc,
    &ObjSysLoopClientDesc,
    &PhysicsLoopClientDesc,
    &PhysicsBaseLoopClientDesc,
    &PlayerLoopClientDesc,
    &SimLoopClientDesc,
    &RenderLoopClientDesc,
    &RenderBaseLoopClientDesc,
    &SimTimeLoopClientDesc,
    &QuestDataLoopClientDesc,
    &FileVarClientDesc,
    &RoomLoopClientDesc, // 1.37: entry 20 (0x006A7CF0)
    NULL
};

// 0x007B4CC8: filled from the modes' IDs at the init (1.37: debug, game,
// base and edit mode).
static tLoopClientID *s_AllClientsModes[2];

// Dromed.exe 0x006A7D28
static sLoopModeDesc s_AllClientsMode = {
    { &LOOPID_AllClients, "All Clients Mode" },
    s_AllClientsModes,
    2
};

// 0x006A7D10
static sLoopModeDesc *s_Modes[] = { &GameLoopMode, &BaseLoopMode, &s_AllClientsMode };

// Dromed.exe 0x0041F950
static void SetupAllClientsMode(void)
{
    unsigned i;

    for (i = 0; i < sizeof(s_AllClientsModes) / sizeof(s_AllClientsModes[0]); ++i)
        s_AllClientsModes[i] = s_Modes[i]->name.pID;
}

// Dromed.exe 0x0041F970: dispatch_noise "<messages>" adds tracking for
// those messages.
static void SetupDispatchNoise(void)
{
    char value[12];
    ulong messages = 0;
    uint flags;
    tLoopMessageSet old;
    ILoop *loop;

    if (!config_get_raw("dispatch_noise", value, sizeof(value)))
        return;
    loop = AppGetObj(ILoop);
    loop->GetDiagnostics(&flags, &old);
    sscanf(value, "%lx", &messages);
    loop->SetDiagnostics(flags | kLoopDiagTracking, messages);
    SafeRelease(loop);
}

// Dromed.exe 0x0041F820
static HRESULT LoopAppInit(void *)
{
    ILoopClientFactory *factory = CreateLoopFactory(s_ClientDescs);
    ILoopManager *manager = AppGetObj(ILoopManager);
    ILoop *loop = AppGetObj(ILoop);
    uint flags = 0, oldFlags;
    tLoopMessageSet oldMessages;
    int heap;
    unsigned i;

    loop->GetDiagnostics(&oldFlags, &oldMessages);
    if (config_get_raw("looptrack", NULL, 0))
        flags |= kLoopDiagTracking;
    if (config_get_raw("looptime", NULL, 0))
        flags |= kLoopDiagTimings;
    if (config_get_raw("loopchk", NULL, 0)) {
        config_get_int("loopchk", &heap);
        flags |= kLoopDiagFrameHeapchk;
    }
    loop->SetDiagnostics(flags, kMsgsAll);
    SafeRelease(loop);
    manager->AddClientFactory(factory, &s_FactoryCookie);
    SafeRelease(factory);
    SetupAllClientsMode();
    for (i = 0; i < sizeof(s_Modes) / sizeof(s_Modes[0]); ++i)
        manager->AddMode(s_Modes[i]);
    manager->SetBaseMode(&LOOPID_BaseMode);
    SetupDispatchNoise();
    SafeRelease(manager);
    return S_OK;
}

// Dromed.exe 0x0041F9E0
static HRESULT LoopAppShutdown(void *)
{
    ILoopManager *manager = AppGetObj(ILoopManager);

    manager->RemoveClientFactory(s_FactoryCookie);
    SafeRelease(manager);
    return S_OK;
}

static HRESULT LoopAppRelease(void *)
{
    return S_OK;
}

// Dromed.exe 0x0041FA10
void LoopAppCreate(void)
{
    // 0x006A7D58: after the loop manager.
    static const sRelativeConstraint constraints[] = {
        { kConstrainAfter, &IID_ILoopManager },
        { kNullConstraint, NULL }
    };
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);
    sAggAddInfo info;

    info.pControl = CreateComplexAggregateControl(NULL, LoopAppRelease, NULL, NULL, LoopAppInit, LoopAppShutdown, NULL);
    info.pID = &IID_LoopApp;
    info.pszName = "LoopApp";
    info.pAggregated = NULL;
    info.controlPriority = 0x4000;
    info.pControlConstraints = constraints;
    AddToAggregate(outer, &info, 1);
    info.pControl->Release();
    SafeRelease(outer);
}
