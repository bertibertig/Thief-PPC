/* Thief PPC: the logic trace (thief_trace.h). */

#include "thief_trace.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

int g_nThiefTrace;
unsigned int g_nThiefLogicTick;
static FILE *gTraceFile;
static char gTraceLast[256];
static unsigned int gTraceLines;

static void TraceWriteLast(void)
{
    if (gTraceLast[0] != 0)
        fputs(gTraceLast, gTraceFile);
    gTraceLast[0] = 0;
}

void ThiefTracePrint(const char *format, ...)
{
    va_list args;

    if (gTraceFile == NULL)
        return;
    TraceWriteLast();
    va_start(args, format);
    vsnprintf(gTraceLast, sizeof(gTraceLast) - 1, format, args);
    va_end(args);
    strcat(gTraceLast, "\n");
    ++gTraceLines;
}

void ThiefTraceDropLast(void)
{
    gTraceLast[0] = 0;
}

unsigned int ThiefTraceLines(void)
{
    return gTraceLines;
}

void ThiefTraceFlush(void)
{
    if (gTraceFile != NULL) {
        TraceWriteLast();
        fflush(gTraceFile);
    }
}

void ThiefTraceOpen(void)
{
    if (gTraceFile == NULL)
        gTraceFile = fopen("THIEFTRACE.txt", "w");
    g_nThiefTrace = gTraceFile != NULL;
}
