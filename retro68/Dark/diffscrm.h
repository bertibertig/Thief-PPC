// Thief PPC: src\dark\diffscrm.h: the "Difficulty" script message
// (sDiffScrMsg) DarkPrepLevelForDifficulty sends to the objects of the
// DiffScript property.
//
// 1.37's is 0x3C bytes: the sScrMsg (0x38), then the difficulty +0x38.
// It has no persistence of its own (it is only ever sent): saved, it
// would be an sScrMsg.
#ifndef DIFFSCRM_H
#define DIFFSCRM_H

#include "scrptmsg.h"

struct sDiffScrMsg : public sScrMsg {
    sDiffScrMsg(ObjID toWhom, int diff) : sScrMsg(toWhom, "Difficulty"), difficulty(diff) {}

    int difficulty;
};

#endif
