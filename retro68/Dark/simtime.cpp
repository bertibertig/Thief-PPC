// Thief PPC: src\sim\simtime.cpp (Dromed.exe module simtime.obj), the sim
// clock: each frame counts its real time clamped to 10..125 ms
// (clamp_frame_time; sSimTimingParams at 0x006B16A0, min_frame_time /
// max_frame_time). The sim state's frame message that advances it is the
// port's frame loop (Unported.cpp) for now.

#include "simtime.h"

static const ulong kMinFrameTime = 10, kMaxFrameTime = 125;

static ulong s_nTicks, s_dTicks;

// Advances the sim by one frame of realMs; returns the frame's sim time.
ulong SimTimeAdvance(ulong realMs)
{
    if (realMs < kMinFrameTime)
        realMs = kMinFrameTime;
    if (realMs > kMaxFrameTime)
        realMs = kMaxFrameTime;
    s_dTicks = realMs;
    s_nTicks += realMs;
    return realMs;
}

// Dromed.exe 0x0044DEA0
ulong GetSimTime(void)
{
    return s_nTicks;
}

// Dromed.exe 0x0044DEB0
ulong GetSimFrameTime(void)
{
    return s_dTicks;
}
