// Thief PPC: x:\prj\tech\winsrc\entrywin\entrywin.cpp: the Windows entry
// point: the command line split into up to 30 arguments after an empty
// program name, then _AppMain.

#include "win32.h"

#include <string.h>

#include "appcore.h"

// Dromed.exe 0x00652A60
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR commandLine, int)
{
    static char programName[1]; // 0x00AA6A9C
    const char *argv[32];
    int argc = 1;

    argv[0] = programName;
    for (argv[1] = strtok(commandLine, " "); argv[argc] != NULL && argc <= 30;)
        argv[++argc] = strtok(NULL, " ");
    return _AppMain(argc, argv);
}
