// Thief PPC: src\sim\simloop.c (Dromed.exe module simloop.obj), the sim
// loop client of the game mode: entering and leaving the mode set the sim
// clock back to real time.

#include "loopids.h"

#include "loopapi.h"
#include "simtime.h"

DEFINE_LG_GUID(LOOPID_SimLoop, 0x327);

// Dromed.exe 0x0044D4D0
static eLoopMessageResult SimLoopReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    switch (message) {
    case kMsgEnd:
        delete (tLoopClientData *)context;
        break;
    case kMsgEnterMode:
    case kMsgExitMode:
        SetSimTimeScale(1.0f);
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x0044D4A0
static ILoopClient *SimLoopClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(SimLoopReceiveMessage, context, desc);
}

// Dromed.exe 0x006B15B0
const sLoopClientDesc SimLoopClientDesc = {
    &LOOPID_SimLoop,
    "Sim Loop Client",
    0x4000,
    kMsgEnd | kMsgNormalFrame | kMsgPauseFrame | kMsgsMode,
    kLCF_Callback,
    { SimLoopClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainAfter, &LOOPID_Player }, kMsgsFrame },
    }
};
