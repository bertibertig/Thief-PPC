// Thief PPC: dispatch.cpp. DispatchMsg goes to the current loop mode;
// without one, to a dispatcher of the base mode that takes only the
// game's messages, kept until the base mode changes.

#include "dispatch.h"
#include "appagg.h"

// The port's own ID (comtools.h).
DEFINE_LG_GUID(LOOPID_AllClients, 0x200);

// The messages of the base-mode dispatcher: Load, Save and the
// application's (all above 0xFFFF) and 0xC00.
#define kPrivateDispatchMessages 0xFFFF0C00UL

static ILoopDispatch *s_pPrivateDispatch;         // 0x007B2948
static tLoopModeID *s_pPrivateModeID = &GUID_NULL; // 0x006A0C10
static eLoopMessage s_CurrentMessage;             // 0x007B294C
static tLoopMessageData s_CurrentData;            // 0x007B2950
static int s_fDispatchActive;                     // 0x007B2954
static sLoopModeInitParm s_NoInitParms[1];        // 0x007B2958, empty list

// Dromed.exe 0x0040C1C0: (re)makes the base-mode dispatcher when the
// base mode changed.
static void UpdatePrivateDispatch(void)
{
    ILoopManager *manager = AppGetObj(ILoopManager);
    ILoopMode *baseMode = manager->GetBaseMode();

    manager->Release();
    if (baseMode == NULL) {
        s_pPrivateModeID = &GUID_NULL;
        s_pPrivateDispatch = NULL;
        return;
    }
    if (IsEqualGUID(baseMode->GetName()->pID, s_pPrivateModeID)) {
        baseMode->Release();
        return;
    }
    SafeRelease(s_pPrivateDispatch);
    s_pPrivateModeID = baseMode->GetName()->pID;
    baseMode->CreatePartialDispatch(s_NoInitParms, kPrivateDispatchMessages, &s_pPrivateDispatch);
    baseMode->Release();
}

// Dromed.exe 0x0040C1B0
void DispatchInit(void)
{
    UpdatePrivateDispatch();
    s_fDispatchActive = TRUE;
}

// Dromed.exe 0x0040C270
void DispatchShutdown(void)
{
    SafeRelease(s_pPrivateDispatch);
    s_pPrivateModeID = &GUID_NULL;
    s_fDispatchActive = FALSE;
}

// Dromed.exe 0x0040C2A0
void DispatchMsg(eLoopMessage message, tLoopMessageData data)
{
    ILoop *loop;
    ILoopDispatch *dispatch;
    eLoopMessage savedMessage;
    tLoopMessageData savedData;

    if (!s_fDispatchActive)
        return;
    loop = AppGetObj(ILoop);
    dispatch = loop->GetCurrentDispatch();
    if (dispatch == NULL) {
        UpdatePrivateDispatch();
        dispatch = s_pPrivateDispatch;
    }
    if (dispatch != NULL) {
        savedMessage = s_CurrentMessage;
        savedData = s_CurrentData;
        s_CurrentMessage = message;
        s_CurrentData = data;
        dispatch->SendMessage(message, data, kDispatchForward);
        s_CurrentMessage = savedMessage;
        s_CurrentData = savedData;
    }
    if (loop != NULL)
        loop->Release();
}

// Dromed.exe 0x0040C320: through a dispatcher of LOOPID_AllClients made
// for this message only.
void DispatchMsgAllClients(eLoopMessage message, tLoopMessageData data, int flags)
{
    ILoopManager *manager;
    ILoopMode *mode;
    ILoopDispatch *dispatch = NULL;
    eLoopMessage savedMessage;
    tLoopMessageData savedData;

    if (!s_fDispatchActive)
        return;
    manager = AppGetObj(ILoopManager);
    mode = manager->GetMode(&LOOPID_AllClients);
    mode->CreatePartialDispatch(s_NoInitParms, message, &dispatch);
    savedMessage = s_CurrentMessage;
    savedData = s_CurrentData;
    s_CurrentMessage = message;
    s_CurrentData = data;
    dispatch->SendMessage(message, data, flags);
    s_CurrentMessage = savedMessage;
    s_CurrentData = savedData;
    SafeRelease(dispatch);
    SafeRelease(manager);
    SafeRelease(mode);
}
