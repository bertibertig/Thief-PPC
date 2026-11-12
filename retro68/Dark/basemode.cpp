// Thief PPC: src\framewrk\basemode.c (Dromed.exe module basemode.obj), the
// base mode: the clients every mode's dispatcher holds besides its own
// (the object system, the database's clients, the sim clock, ...). Its
// first slot is the game's own base clients (BaseModeSetGameSpecClient:
// Dark's "Dark Base mode clients").
//
// Left out of the list: the editor's clients (EditGeom, Brush List).

#include "loopids.h"

#include <stddef.h>

#include "filevar.h"
#include "loopapi.h"
#include "objloop.h"
#include "quesloop.h"
#include "simtime.h"

DEFINE_LG_GUID(LOOPID_BaseMode, 0x324);
DEFINE_LG_GUID(LOOPID_Base, 0x323);

// 0x0069F8F8
static tLoopClientID *s_BaseModeClients[] = {
    &GUID_NULL, // the game's
    &LOOPID_Test,
    &LOOPID_Base,
    &LOOPID_ObjSys,
    &LOOPID_AI,
    &LOOPID_Player,
    &LOOPID_PhysicsBase,
    &LOOPID_WR,
    &LOOPID_Schema,
    &LOOPID_SimTime,
    &LOOPID_Sound,
    &LOOPID_ActReact,
    &LOOPID_Room,
    &LOOPID_Biped,
    &LOOPID_RenderBase,
    &LOOPID_Quest,
    &LOOPID_AnimTexture,
    &LOOPID_FileVar,
};

// Dromed.exe 0x0069F948
sLoopModeDesc BaseLoopMode = {
    { &LOOPID_BaseMode, "Base Mode" },
    s_BaseModeClients,
    sizeof(s_BaseModeClients) / sizeof(s_BaseModeClients[0])
};

// Dromed.exe 0x004063E0
void BaseModeSetGameSpecClient(tLoopClientID *id)
{
    s_BaseModeClients[0] = id;
}

// Dromed.exe 0x00406420: nothing but its context.
static eLoopMessageResult BaseReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    if (message == kMsgEnd)
        delete (tLoopClientData *)context;
    return kLoopDispatchContinue;
}

// Dromed.exe 0x004063F0
static ILoopClient *BaseClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(BaseReceiveMessage, context, &BaseLoopClientDesc);
}

// Dromed.exe 0x0069F978
const sLoopClientDesc BaseLoopClientDesc = {
    &LOOPID_Base,
    "Base Client",
    0x4000,
    kMsgEnd | kMsgsFrame | kMsgsMode,
    kLCF_Callback,
    { BaseClientFactory }
};
