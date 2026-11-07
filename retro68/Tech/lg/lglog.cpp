// Thief PPC: x:\prj\tech\libsrc\lg\lglog.cpp (part).

#include <stdarg.h>
#include <stdio.h>

#include "lg.h"

static char s_LogFmtBuffer[1024]; // Dromed.exe 0x009FE0E0

// Dromed.exe 0x005D1780: one static buffer, the caller uses the text
// before the next call (the original holds the core thread lock).
const char *LogFmt(const char *format, ...)
{
    va_list arguments;

    s_LogFmtBuffer[0] = 0;
    va_start(arguments, format);
    vsnprintf(s_LogFmtBuffer, 0x3FF, format, arguments);
    va_end(arguments);
    return s_LogFmtBuffer;
}
