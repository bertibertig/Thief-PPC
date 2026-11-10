// Thief PPC: simtime.h, the sim clock in milliseconds (simtime.cpp).

#ifndef THIEF_SIMTIME_H
#define THIEF_SIMTIME_H

typedef unsigned long ulong;

ulong SimTimeAdvance(ulong realMs);
ulong GetSimTime(void);
ulong GetSimFrameTime(void);

#endif
