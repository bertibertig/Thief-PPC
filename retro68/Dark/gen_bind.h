// Thief PPC: src\framewrk\gen_bind.h, the input binder's player variables
// and the game's binder setup (gen_bind.cpp).
#ifndef GEN_BIND_H
#define GEN_BIND_H

#include "inpbnd_i.h"

// The application's input binder (an aggregate member).
extern IInputBinder *g_pInputBinder;

// The variables and the .bnd files, once the binder exists.
void InitIBVars(void);
// The game's own variables, registered by InitIBVars (drk_bind.cpp).
void SetGameIBVarsFunc(void (*func)(void));
// The binder's handler on the screen for events; context entered.
void InstallIBHandler(ulong context, ulong events, int poll);
void RemoveIBHandler(void);

// drk_bind.cpp
void InitDarkIBVars(void);

#endif
