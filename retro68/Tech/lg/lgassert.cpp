// Thief PPC: x:\prj\tech\libsrc\lg\lgassert.cpp (part).

#include "lg.h"

static int g_fQuietAssert;
static int s_bInAssert; // Dromed.exe 0x009FDC04

// Dromed.exe 0x005D13B0. The original logs "Assertion Failure: <text>",
// prints it to the mono screen and asks in a message box: Yes traps into
// the debugger, No exits, Cancel continues and mutes later boxes. The
// port has no box: it logs and continues, as Cancel did.
void CriticalMsg(const char *text, const char *file, int line)
{
    const char *name;

    if (text == NULL)
        text = "An invalid state was detected. Please report this.";
    if (file == NULL)
        file = "";
    name = strrchr(file, '\\');
    name = name ? name + 1 : file;
    if (s_bInAssert)
        return;
    s_bInAssert = 1;
    ThiefLogAlways("Assertion Failure: %s (%s, line %d)", text, name, line);
    g_fQuietAssert = 1;
    s_bInAssert = 0;
}
