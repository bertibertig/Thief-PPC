// Thief PPC: src\framewrk\scrnloop.c (Dromed.exe module scrnloop.obj),
// the screen manager's loop client: a frame starts and ends on the screen
// (ScrnStartFrame/ScrnEndFrame); entering a mode sets its screen mode
// (the client's data) and the hardware renderer, leaving it shuts them
// down.
//
// Port: the screen manager (scrnman.cpp, scrnmode.cpp), the palette
// manager and gamma are stand-ins (UnportedGame.cpp: the game mode's
// screen from game_screen_size, the software or the lgd3d renderer);
// the mode's palette resource, porthw_init and portal_set_mem_rect_row
// are done there.

#include "loopids.h"

#include "loopapi.h"
#include "loopmsg.h"
#include "UnportedGame.h"

DEFINE_LG_GUID(LOOPID_ScrnMan, 0x32D);

// Dromed.exe 0x00449C60
static eLoopMessageResult ScrnManReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    switch (message) {
    case kMsgBeginFrame:
        ScrnStartFrame();
        break;
    case kMsgEndFrame:
        ScrnEndFrame();
        break;
    case kMsgEnterMode:
    case kMsgResumeMode:
        ScrnStandInSetMode();
        break;
    case kMsgSuspendMode:
    case kMsgExitMode:
        ScrnStandInTerm();
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x00449E90: the mode's data is the client's context.
static ILoopClient *CreateScrnManClient(const sLoopClientDesc *desc, tLoopClientData data)
{
    return CreateSimpleLoopClient(ScrnManReceiveMessage, data, &ScrnManClientDesc);
}

// Dromed.exe 0x006B0818
const sLoopClientDesc ScrnManClientDesc = {
    &LOOPID_ScrnMan,
    "Screen Manager",
    0x4000,
    kMsgBeginFrame | kMsgEndFrame | kMsgsMode | kMsgAppInit | kMsgAppTerm | kMsgVisual,
    kLCF_Callback,
    { CreateScrnManClient },
    { 0, 0, 0, 0 },
    {
        { { kConstrainAfter, &LOOPID_Resource }, kMsgsMode },
        { { kConstrainAfter, &LOOPID_UI }, kMsgVisual },
        { { kConstrainBefore, &LOOPID_WR }, kMsgAppInit | kMsgAppTerm },
    }
};
