#ifndef THIEF_TRACE_H
#define THIEF_TRACE_H

#ifdef __cplusplus
extern "C" {
#endif

/* The logic trace: per-frame lines of the simulation (player position, AI
   states; Phase 5), written to THIEFTRACE.txt after the script's "trace"
   command, to compare with the same lines from the reference. */
extern int g_nThiefTrace;
void ThiefTraceOpen(void);
void ThiefTracePrint(const char *format, ...);
/* Takes back the last line. */
void ThiefTraceDropLast(void);
/* The lines so far (to know whether a line is still the last one). */
unsigned int ThiefTraceLines(void);
void ThiefTraceFlush(void);
#define ThiefTRACE(...) \
    do { \
        if (g_nThiefTrace) \
            ThiefTracePrint(__VA_ARGS__); \
    } while (0)
/* The logic tick the script's "tick" command waits for; the game sets it. */
extern unsigned int g_nThiefLogicTick;


#ifdef __cplusplus
}
#endif

#endif
