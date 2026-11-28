// Thief PPC: src\dark\dmgscrpt.h (Dromed.exe module dmgscrpt.obj): the
// "Slain" script message (sSlayMsg) the damage model sends to an object
// it slays.
//
// 1.37's is 0x40 bytes: the sScrMsg (0x38), the culprit +0x38 and the
// kind of damage +0x3C. Its persistence (Dromed.exe 0x004C9070: the
// sScrMsg's fields, int version 1, the culprit remapped on load, the
// kind; factory 0x004C8FA0, GetName 0x004C9060) comes with the damage
// model (not ported); until then nothing sends it.
#ifndef DAMGSCRM_H
#define DAMGSCRM_H

#include "scrptmsg.h"

struct sSlayMsg : public sScrMsg {
    sSlayMsg() : culprit(0), kind(0) {}
    sSlayMsg(ObjID toWhom, ObjID culpritObj, int damageKind)
        : sScrMsg(toWhom, "Slain"), culprit(culpritObj), kind(damageKind)
    {
    }

    ObjID culprit;
    int kind;
};

#endif
