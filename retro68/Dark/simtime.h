// Thief PPC: src\sim\simtime.h: the sim clock in milliseconds
// (simtime.cpp). The sim time client advances it at each frame's start
// by the loop's frame time, clamped and scaled by the timing parameters.

#ifndef THIEF_SIMTIME_H
#define THIEF_SIMTIME_H

#include "looptype.h"

struct sSimTimingParams {
    ulong min_frame_time; // ms
    ulong max_frame_time; // ms, (ulong)-1 for none
    float scale;          // 1.0: real time; not applied at 0 or below
};

ulong GetSimTime(void);
ulong GetSimFrameTime(void);
ulong GetSimFileTime(void);
void SetSimTime(ulong time);
void SetSimTimePassing(int passing);
int IsSimTimePassing(void);
void SetSimTimingParams(const sSimTimingParams *params);
const sSimTimingParams *GetSimTimingParams(void);
void SetSimTimeScale(float scale);

DECLARE_LG_GUID(LOOPID_SimTime);
extern const sLoopClientDesc SimTimeLoopClientDesc;

#endif
