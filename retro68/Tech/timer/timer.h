// Thief PPC: x:\prj\tech\h\timer.h: the millisecond clock of the tech
// libraries (timer\tmwin32.c).
#ifndef TIMER_H
#define TIMER_H

#include "lg.h"

#ifdef __cplusplus
extern "C" {
#endif

ulong tm_get_millisec_unrecorded(void);
ulong tm_get_millisec(void);

#ifdef __cplusplus
}
#endif

#endif
