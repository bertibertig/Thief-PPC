// Thief PPC: src\dark\drkinit.c (Dromed.exe module drkinit.obj), the Dark
// game's application services: an aggregate member "THE DARK PROJECT"
// whose init adds Dark's loop clients and their modes and makes them the
// game mode's and the base mode's game clients.
//
// Not reconstructed yet: the damage model (InitSimpleDamageModel), the
// inventory (InventoryCreate), the AI's services
// (DarkAICreateAppServices). engfeat's clients (EngineFeaturesCreate,
// engfeat.cpp) come last in DarkInit.

#include "drkinit.h"

#include <stddef.h>

#include "aggmemb.h"
#include "appagg.h"
#include "drkloop.h"
#include "engfeat.h"
#include "loopapi.h"
#include "loopids.h"

DEFINE_LG_GUID(UUID_Dark, 0x340);

static tLoopClientCookie s_DarkFactoryCookie; // 0x009CF75C

// 0x0077FB80
static const sLoopClientDesc *s_DarkClientDescs[] = { &DarkSimLoopClientDesc, &DarkRenderLoopClientDesc, NULL };

// 0x0077FB90
static sLoopModeDesc *s_DarkModes[] = { &DarkGameClientsMode, &DarkBaseClientsMode };

// Dromed.exe 0x00592480
static HRESULT DarkInit(void *)
{
    ILoopManager *manager = AppGetObj(ILoopManager);
    ILoopClientFactory *factory = CreateLoopFactory(s_DarkClientDescs);
    unsigned i;

    manager->AddClientFactory(factory, &s_DarkFactoryCookie);
    SafeRelease(factory);
    for (i = 0; i < sizeof(s_DarkModes) / sizeof(s_DarkModes[0]); ++i)
        manager->AddMode(s_DarkModes[i]);
    GameModeSetGameSpecClient(&LOOPID_DarkGameClients);
    BaseModeSetGameSpecClient(&LOOPID_DarkBaseClients);
    EngineFeaturesCreate();
    SafeRelease(manager);
    return S_OK;
}

// Dromed.exe 0x00592500
static HRESULT DarkEnd(void *)
{
    ILoopManager *manager = AppGetObj(ILoopManager);

    manager->RemoveClientFactory(s_DarkFactoryCookie);
    SafeRelease(manager);
    return S_OK;
}

static HRESULT DarkRelease(void *)
{
    return S_OK;
}

// Dromed.exe 0x005923C0
static void CreateDarkStuff(void)
{
    // 0x0077FB98: after the loop manager, before LoopApp (which copies the
    // modes' client lists when it adds them).
    static const sRelativeConstraint constraints[] = {
        { kConstrainAfter, &IID_ILoopManager },
        { kConstrainBefore, &IID_LoopApp },
        { kNullConstraint, NULL }
    };
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);
    sAggAddInfo info;

    info.pControl = CreateComplexAggregateControl(NULL, DarkRelease, NULL, NULL, DarkInit, DarkEnd, NULL);
    info.pID = &UUID_Dark;
    info.pszName = "THE DARK PROJECT";
    info.pAggregated = NULL;
    info.controlPriority = 0x4000;
    info.pControlConstraints = constraints;
    AddToAggregate(outer, &info, 1);
    info.pControl->Release();
    SafeRelease(outer);
}

// Dromed.exe 0x005923A0
extern "C" void CreateDark(void)
{
    CreateDarkStuff();
}
