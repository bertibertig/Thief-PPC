// Thief PPC: src\ui\uiloop.c (Dromed.exe module uiloop.obj, the "Low-level
// UI" client at 0x0045AC00): each frame polls the ui (uiPoll: the mouse's
// move event while motion polling is on, the joystick).
//
// Port: the ui library, the gadget roots (LGadSetupRoot, LGadSwitchRoot)
// and the slabs are stand-ins (UnportedInput.cpp); uiPoll is
// UnportedInputFrame, and entering a mode gives the stand-in the screen
// the pointer is kept in. uiapp.cpp's motion polling (TRUE from the
// application's init on) is set here at the application's init.

#include "loopids.h"

#include "event.h"
#include "loopapi.h"
#include "loopmsg.h"
#include "PortDebug.h"
#include "simtime.h"
#include "UnportedGame.h"
#include "UnportedInput.h"

DEFINE_LG_GUID(LOOPID_UI, 0x32E);

// Dromed.exe 0x0045AC00
static eLoopMessageResult UIReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    short width, height;

    switch (message) {
    case kMsgNormalFrame:
    case kMsgPauseFrame:
        // Port: the free camera (ppc_fly) reads the pointer itself and
        // keeps it in the middle of its own screen.
        if (!PortDebugFly())
            UnportedInputFrame(GetSimFrameTime());
        break;
    case kMsgEnd:
        delete (tLoopClientData *)context;
        break;
    case kMsgEnterMode:
    case kMsgResumeMode:
        ScrnStandInGetSize(&width, &height);
        UnportedInputSetScreen(width, height);
        break;
    case kMsgAppInit:
        uiSetMouseMotionPolling(TRUE);
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x0045ABD0
static ILoopClient *UIClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(UIReceiveMessage, context, desc);
}

// Dromed.exe 0x006B3478 (the application init is the port's, see above)
const sLoopClientDesc UILoopClientDesc = {
    &LOOPID_UI,
    "Low-level UI",
    0x4000,
    kMsgEnd | kMsgsFrame | kMsgsMode | kMsgVisual | kMsgAppInit,
    kLCF_Callback,
    { UIClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainAfter, &LOOPID_ScrnMan }, kMsgsMode | kMsgNormalFrame | kMsgPauseFrame },
        { { kConstrainAfter, &LOOPID_Resource }, kMsgsMode },
    }
};
