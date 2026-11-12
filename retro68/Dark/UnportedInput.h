// Thief PPC: the game mode's input stand-ins (UnportedInput.cpp).
#ifndef UNPORTED_INPUT_H
#define UNPORTED_INPUT_H

#include "thief_platform.h"

// The screen the pointer is kept in the middle of.
void UnportedInputSetScreen(short width, short height);
// A window message as the ui events kbsys and mousesys would make.
void UnportedInputMessage(const MSG *message);
// Once per frame: the mouse's move event (with motion polling) and the
// head's controlled pitch over ms.
void UnportedInputFrame(ulong ms);

#endif
