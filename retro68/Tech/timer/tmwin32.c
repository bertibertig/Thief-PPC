// Thief PPC: x:\prj\tech\libsrc\timer\tmwin32.c. The original asks the
// game shell set by tm_init (IGameShell::GetTimerTick) and passes the time
// through the input recorder; the port has neither yet and reads the
// platform's millisecond clock.

#include "timer.h"

// Dromed.exe 0x005FA0A0 (partial: no game shell)
ulong tm_get_millisec_unrecorded(void)
{
    return timeGetTime();
}

// Dromed.exe 0x005FA0D0 (partial: no recorder)
ulong tm_get_millisec(void)
{
    return tm_get_millisec_unrecorded();
}
