// Thief PPC: r:\prj\cam\src\init.h.
#ifndef INIT_H
#define INIT_H

extern int g_argc;
extern const char **g_argv;

long CoreEngineCreateObjects(int argc, const char *argv[]);
void AppShutdownConfig(void);
long CoreEngineAppInit(void);
long CoreEngineAppExit(void);

// main.cpp: the mode the application's loop starts in.
struct sLoopInstantiator;
extern sLoopInstantiator *gPrimordialMode;

#endif
