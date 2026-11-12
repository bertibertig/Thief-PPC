// Thief PPC: x:\prj\tech\h\appcore.h, the application core: the
// application aggregate, _AppMain and the functions every application
// provides.
#ifndef APPCORE_H
#define APPCORE_H

#include "aggmemb.h"

// Create the application aggregate and make it the one AppGetObj asks.
HRESULT AppAggregateCreate(REFIID id);
// AppExit when the application was initialized, then end and release the
// aggregate (atexit).
void AppOnExit(void);
// The application's entry (from WinMain).
int _AppMain(int argc, const char *argv[]);

// The application's own (the game: initedit.cpp, main.cpp): 0 on
// success.
long AppCreateObjects(int argc, const char *argv[]);
long AppInit(void);
long AppMain(int argc, const char *argv[]);
long AppExit(void);

#endif
