// Thief PPC: src\script\simscrm.h: the "Sim" script message (sSimMsg),
// which cSimMan::SendMsg sends to every concrete object when the sim
// starts (starting TRUE) or stops (FALSE).
//
// 1.37's sSimMsg is 0x3C bytes: the sScrMsg (0x38), then starting (a
// 4-byte true_bool) +0x38. Persistence (simman.obj): the sScrMsg's, then
// int version 1 and starting; its factory makes one starting TRUE.
#ifndef SIMSCRM_H
#define SIMSCRM_H

#include "scrptmsg.h"

#define kSimMsgVer 1

struct sSimMsg : public sScrMsg {
    // Dromed.exe 0x0044D960
    sSimMsg(ObjID toWhom = 0, BOOL fStarting = TRUE) : sScrMsg(toWhom, "Sim"), starting(fStarting) {}

    PERSIST_DECLARE_PERSISTENT();

    BOOL starting;
};

#endif
