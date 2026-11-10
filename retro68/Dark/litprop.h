// Thief PPC: litprop.cpp (part): the AnimLight property's lights.
#ifndef LITPROP_H
#define LITPROP_H

#include "lg.h"

// The mission's P$AnimLight entries (the stand-in object reader), then
// ObjAnimLightReset; logs the count.
void AnimLightLoadMission(void);
void AnimLightFreeMission(void);
// Dromed.exe 0x0041E7B0: every light's cells flagged at its current
// brightness.
void ObjAnimLightReset(void);
// Dromed.exe 0x0041E640: every light's timer advanced by ms.
void ObjAnimLightFrameUpdate(long ms);

#endif
