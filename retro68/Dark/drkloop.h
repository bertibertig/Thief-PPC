// Thief PPC: src\dark\drkloop.h: Dark's loop clients and the modes that
// group them (drkloop.c, data only in 1.37), and the base and game modes'
// game client slots.
#ifndef DRKLOOP_H
#define DRKLOOP_H

#include "looptype.h"

extern sLoopModeDesc DarkGameClientsMode;
extern sLoopModeDesc DarkBaseClientsMode;

void GameModeSetGameSpecClient(tLoopClientID *id);
void BaseModeSetGameSpecClient(tLoopClientID *id);
sLoopInstantiator *DescribeGameMode(int minorMode);

#endif
