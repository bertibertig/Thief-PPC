// Thief PPC: src\dark\drkrloop.c (Dromed.exe module drkrloop.obj), "Dark
// Rendering": after the renderer, Dark's own frame (the HUD's parts, the
// inventory's objects); the object renderer's init and term.
//
// Not reconstructed yet: InvUIRender, dark_init_object_rend,
// dark_term_object_rend, rendobj_exit.

#include "loopids.h"

#include "drkgame.h"
#include "loopapi.h"
#include "loopmsg.h"
#include "objloop.h"
#include "simstate.h"

DEFINE_LG_GUID(LOOPID_DarkRender, 0x330);

// Dromed.exe 0x0059EF80
static eLoopMessageResult DarkRenderReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    switch (message) {
    case kMsgNormalFrame:
        if (SimStateCheckFlags(kSimRender))
            dark_rend_update_frame();
        break;
    case kMsgEnd:
        delete (tLoopClientData *)context;
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x0059EF50
static ILoopClient *DarkRenderClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(DarkRenderReceiveMessage, context, desc);
}

// Dromed.exe 0x00781818
const sLoopClientDesc DarkRenderLoopClientDesc = {
    &LOOPID_DarkRender,
    "Dark Rendering",
    0x4000,
    kMsgEnd | kMsgNormalFrame | kMsgPauseFrame | kMsgsMode | kMsgAppInit | kMsgAppTerm,
    kLCF_Callback,
    { DarkRenderClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainAfter, &LOOPID_SimLoop }, kMsgsFrame },
        { { kConstrainAfter, &LOOPID_Render }, kMsgNormalFrame | kMsgPauseFrame | kMsgAppInit | kMsgAppTerm },
        { { kConstrainAfter, &LOOPID_ObjSys }, kMsgAppInit | kMsgAppTerm },
    }
};
