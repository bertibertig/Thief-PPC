// Thief PPC: src\sim\simstate.h: the sim state, a set of flags the loop
// clients check before they run a frame's part (simstate.c). A mode makes
// its own state current (game mode: all flags set) and puts the old one
// back when it ends; a pause puts a copy in front of it.
#ifndef SIMSTATE_H
#define SIMSTATE_H

typedef unsigned long ulong;

struct SimState {
    ulong flags;
};

// The flags the 1.37 clients check (simflags.h).
enum {
    kSimPhysics = 0x0001,    // physloop: motions and physics
    kSimTimePasses = 0x0008, // simtime: the clock runs (SetSimTimePassing)
    kSimGameSpec = 0x0040,   // drksloop, engfeat: the game's own frame
    kSimRender = 0x8000      // rendloop, drkrloop: the frame is drawn
};

void SimStateSet(SimState *state);
SimState *SimStateGet(void);
ulong SimStateCheckFlags(ulong flags);
void SimStateSetFlags(ulong flags, int set);
void SimStatePause(void);
void SimStateUnpause(void);

#endif
