// Thief PPC: src\sim\simstate.c (Dromed.exe module simstate.obj).

#include "simstate.h"

#include <stddef.h>

// The state without a mode (0x007D33C4) and the current one (0x006B1CAC).
static SimState s_DefaultState;
static SimState *s_pState = &s_DefaultState;
// SimStatePause's copy: its flags (0x007D33D0, 0 from the start), the
// state it replaced, the nesting count.
static SimState s_PauseState;
static ulong s_PauseFlags;
static SimState *s_pPausedState;
static int s_nPause;

// Dromed.exe 0x0044EED0: NULL is the default state.
void SimStateSet(SimState *state)
{
    s_pState = state != NULL ? state : &s_DefaultState;
}

// Dromed.exe 0x0044EEF0
SimState *SimStateGet(void)
{
    return s_pState;
}

// Dromed.exe 0x0044EF00
ulong SimStateCheckFlags(ulong flags)
{
    return flags & s_pState->flags;
}

// Dromed.exe 0x0044EF10
void SimStateSetFlags(ulong flags, int set)
{
    if (set)
        s_pState->flags |= flags;
    else
        s_pState->flags &= ~flags;
}

// Dromed.exe 0x0044EF40: the first pause puts a state with the pause
// flags in front of the current one.
void SimStatePause(void)
{
    if (++s_nPause == 1) {
        s_PauseState.flags = s_PauseFlags;
        s_pPausedState = s_pState;
        s_pState = &s_PauseState;
    }
}

// Dromed.exe 0x0044EF80
void SimStateUnpause(void)
{
    if (s_nPause == 1 && s_pState == &s_PauseState && s_pPausedState != NULL)
        s_pState = s_pPausedState;
    --s_nPause;
}
