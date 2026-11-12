// Thief PPC: src\framewrk\loopmsg.h: the game's own loop messages, in the
// user bits above the darkloop ones (kMsgApp1.. in LoopGetMessageName).
#ifndef LOOPMSG_H
#define LOOPMSG_H

#include "looptype.h"

enum {
    kMsgAppInit = 0x200000,  // loopapp: once, the systems' init
    kMsgAppTerm = 0x400000,  // loopapp: once, at the end
    kMsgVisual = 0x1000000   // the palette or the screen's look changed
};

#endif
