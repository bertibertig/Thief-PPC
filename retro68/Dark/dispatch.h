// Thief PPC: dispatch.cpp: sends a loop message (kMsgLoad, kMsgSave and
// the game's own) to the clients of the running mode, or, before a mode
// runs, to those of the base mode.
#ifndef DISPATCH_H
#define DISPATCH_H

#include "loopapi.h"

// The mode whose dispatcher reaches every client (DispatchMsgAllClients).
DECLARE_LG_GUID(LOOPID_AllClients);

void DispatchInit(void);
void DispatchShutdown(void);
void DispatchMsg(eLoopMessage message, tLoopMessageData data);
void DispatchMsgAllClients(eLoopMessage message, tLoopMessageData data, int flags);

#endif
