#ifndef THIEF_AUTOTEST_H
#define THIEF_AUTOTEST_H

/* PPC-only scripted input for unattended tests on the real Mac and in
   emulators, taken over from JA2 PPC (ja2_autotest.c). There is no
   original counterpart. When options.cfg names a script (autotest=<file>),
   the shell runs it from its event pump: it pushes SDL input events,
   saves the game picture as BMP files and logs results to
   THIEFAUTOTEST.log beside the app (tools/machw.py autotest collects them).
   Without a script every entry point returns at once. */

#ifdef __cplusplus
extern "C" {
#endif

void ThiefAutotestInit(const char *script);
/* From the shell's event pump, before it takes the SDL events. */
void ThiefAutotestStep(void);
/* After every picture shown (counts frames, takes pending shots). */
void ThiefAutotestPresented(void);
/* A shot waits for the next picture shown. */
int ThiefAutotestShotPending(void);
/* The pending shot wants the mouse pointer in it ("shot <name> pointer"). */
int ThiefAutotestWantsPointer(void);
void ThiefAutotestShutdown(void);
int ThiefAutotestActive(void);
int ThiefAutotestShouldQuit(void);
/* The game's own script commands: the handler returns 1 when it knew the
   command (Dark/PortDebug.cpp). */
void ThiefAutotestSetGameCommands(int (*handler)(const char *command, const char *argument));


#ifdef __cplusplus
}
#endif

#endif
