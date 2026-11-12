/* Thief PPC: the shell of the 32-bit Linux host build (tools/host_run.sh)
 * in place of sdl.c: no window, no input device, the log on stderr. A
 * debugging aid (gdb, fast turnaround); the Mac stays the reference.
 *
 * THIEF_ROOT          bundle folder (the virtual root of all paths)
 * THIEF_HOST_SECONDS  close the game window after this many seconds
 * THIEF_MCI_DUMP      file that receives the CD audio played (mci_cdaudio.c)
 * THIEF_HOST_SHOT     BMP of the primary surface, written when the window
 *                    is closed after THIEF_HOST_SECONDS, or at
 * THIEF_HOST_SHOT_AT  this many seconds
 * THIEF_HOST_ESCAPE_AT  Escape is pressed (and released 0.2 s later)
 * THIEF_HOST_ARGS     the game's command line (options.cfg command_line= on
 *                    the Mac), e.g. "ppc_mission=1 ppc_location=..."
 * THIEF_HOST_SCRIPT   input script, one command per line ('#' comments):
 *                    wait <ms>, move <x> <y>, click <x> <y> (game picture
 *                    coordinates), key <Escape|Return|Space|letter>,
 *                    hold <key> <ms> (waits until the key is up),
 *                    shot <file.bmp> [pointer], the game's commands
 *                    (goto, where: Dark/PortDebug.cpp); the window closes
 *                    at its end
 */

#include <stdarg.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "thief_trace.h"
#include "win32.h"
#include "ddraw.h"
#include "thief_platform.h"

static DWORD gStartTick;
static DWORD gRunMilliseconds;
static int gCloseSent;

static void WriteLog(const char *format, va_list arguments)
{
    fprintf(stderr, "%7lu ", (unsigned long)(GetTickCount() - gStartTick));
    vfprintf(stderr, format, arguments);
    fputc('\n', stderr);
}

void ThiefLog(const char *format, ...)
{
#if defined(THIEF_DEBUG_BUILD)
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
#else
    (void)format;
#endif
}

void ThiefLogAlways(const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
}

static LONG gMouseX, gMouseY;

/* The primary surface as a 24-bit BMP (RGB565 expanded), with the
   software mouse pointer if asked. */
static void WriteShot(const char *path, int pointer)
{
    unsigned int width, height, pitch, x, y;
    const unsigned short *pixels = ThiefDDrawPrimary(&width, &height, &pitch);
    unsigned char header[54] = {'B', 'M'};
    unsigned int row = (width * 3 + 3) & ~3u, size = 54 + row * height;
    unsigned char *line;
    FILE *file;

    RECT drawn;

    if (pixels == NULL || (file = fopen(path, "wb")) == NULL)
        return;
    if (pointer)
        ThiefCursorDraw((unsigned short *)pixels, pitch, (int)width, (int)height, (int)gMouseX, (int)gMouseY, &drawn);
    ThiefWriteLE32(header + 2, size);
    ThiefWriteLE32(header + 10, 54);
    ThiefWriteLE32(header + 14, 40);
    ThiefWriteLE32(header + 18, width);
    ThiefWriteLE32(header + 22, height);
    ThiefWriteLE16(header + 26, 1);
    ThiefWriteLE16(header + 28, 24);
    fwrite(header, 1, sizeof(header), file);
    line = (unsigned char *)calloc(row, 1);
    for (y = height; y-- > 0;) {
        const unsigned short *from = (const unsigned short *)((const unsigned char *)pixels + y * pitch);
        for (x = 0; x < width; ++x) {
            unsigned p = from[x], r = (p >> 11) & 0x1F, g = (p >> 5) & 0x3F, b = p & 0x1F;
            line[x * 3] = (unsigned char)((b << 3) | (b >> 2));
            line[x * 3 + 1] = (unsigned char)((g << 2) | (g >> 4));
            line[x * 3 + 2] = (unsigned char)((r << 3) | (r >> 2));
        }
        fwrite(line, 1, row, file);
    }
    free(line);
    fclose(file);
    if (pointer)
        ThiefCursorUndraw((unsigned short *)pixels, pitch);
    ThiefLog("host: primary surface %ux%u written to %s", width, height, path);
}

/* THIEF_HOST_SCRIPT: the subset of the autotest commands (thief_autotest.c)
   the host needs to walk through the menus. */
static FILE *gScript;
static int (*gGameCommand)(const char *command, const char *argument);

/* The game's own script commands (thief_autotest.h; Dark/PortDebug.cpp). */
/* The host's shots read the primary surface whenever they come. */
int ThiefShellWantsPicture(void)
{
    return 1;
}

/* The host's RAVE device is a memory buffer of the game's size. */
void ThiefShellHardwareDisplay(int on)
{
    (void)on;
}

void ThiefShellHardwareFrame(void)
{
}

void ThiefAutotestSetGameCommands(int (*handler)(const char *command, const char *argument))
{
    gGameCommand = handler;
}
static DWORD gScriptWait;
static UINT gKeyUp;
static DWORD gKeyUpAt;

static void CursorPos(LONG *x, LONG *y)
{
    *x = gMouseX;
    *y = gMouseY;
}

static void SetPointerPos(int x, int y)
{
    gMouseX = x;
    gMouseY = y;
}

static LPARAM MouseLParam(void)
{
    return (LPARAM)((gMouseY << 16) | (gMouseX & 0xffff));
}

/* The script's SDL key names as virtual keys. */
static UINT ScriptKey(const char *name)
{
    return strcmp(name, "Escape") == 0 ? VK_ESCAPE : strcmp(name, "Return") == 0 ? VK_RETURN
         : strcmp(name, "Space") == 0 ? VK_SPACE : strcmp(name, "Left") == 0 ? VK_LEFT
         : strcmp(name, "Right") == 0 ? VK_RIGHT : strcmp(name, "Up") == 0 ? VK_UP
         : strcmp(name, "Down") == 0 ? VK_DOWN : strcmp(name, "Backspace") == 0 ? VK_BACK
         : strcmp(name, "F12") == 0 ? VK_F12
         : strncmp(name, "Keypad ", 7) == 0 ? (UINT)(VK_NUMPAD0 + name[7] - '0')
         : strcmp(name, "Shift") == 0 || strcmp(name, "Left Shift") == 0 ? VK_SHIFT
         : strcmp(name, "Ctrl") == 0 || strcmp(name, "Left Ctrl") == 0 ? VK_CONTROL
         : strcmp(name, "Alt") == 0 || strcmp(name, "Left Alt") == 0 ? VK_MENU
         : strcmp(name, "PageUp") == 0 ? VK_PRIOR : strcmp(name, "PageDown") == 0 ? VK_NEXT
         : strcmp(name, "End") == 0 ? VK_END : strcmp(name, "Home") == 0 ? VK_HOME
         : (UINT)(unsigned char)toupper((unsigned char)name[0]);
}

/* The key message's lParam as the SDL shell makes it: the scan code, the
   extended bit for the navigation keys, the previous state for key up. */
static LPARAM KeyLParam(UINT key, int down)
{
    LPARAM extended = key == VK_LEFT || key == VK_RIGHT || key == VK_UP || key == VK_DOWN || key == VK_PRIOR ||
                      key == VK_NEXT || key == VK_HOME || key == VK_END ? 0x01000000 : 0;

    return 1 | ((LPARAM)MapVirtualKeyA(key, 0) << 16) | extended | (down ? 0 : (LPARAM)0xC0000000);
}

static unsigned int gScriptTick;

static void ScriptStep(void)
{
    char line[160], command[16], argument[128];
    int x, y;

    if (gKeyUp && GetTickCount() >= gKeyUpAt) {
        ThiefSetKeyState((int)gKeyUp, 0);
        ThiefPostInput(WM_KEYUP, gKeyUp, KeyLParam(gKeyUp, 0));
        gKeyUp = 0;
    }
    while (gScript != NULL && GetTickCount() >= gScriptWait && g_nThiefLogicTick >= gScriptTick && ThiefMainWindow()) {
        if (!fgets(line, sizeof(line), gScript)) {
            fclose(gScript);
            gScript = NULL;
            ThiefLog("host script: end, closing the window");
            PostMessageA(ThiefMainWindow(), WM_CLOSE, 0, 0);
            return;
        }
        argument[0] = '\0';
        if (line[0] == '#' || sscanf(line, "%15s %127[^\n]", command, argument) < 1)
            continue;
        ThiefLog("host script: %s", strtok(line, "\n"));
        if (strcmp(command, "trace") == 0) {
            ThiefTraceOpen();
        } else if (strcmp(command, "tick") == 0) {
            gScriptTick = (unsigned int)atoi(argument);
        } else if (strcmp(command, "wait") == 0) {
            gScriptWait = GetTickCount() + (DWORD)atoi(argument);
        } else if (strcmp(command, "move") == 0 && sscanf(argument, "%d %d", &x, &y) == 2) {
            gMouseX = x;
            gMouseY = y;
            ThiefPostInput(WM_MOUSEMOVE, 0, MouseLParam());
        } else if (strcmp(command, "click") == 0 && sscanf(argument, "%d %d", &x, &y) == 2) {
            gMouseX = x;
            gMouseY = y;
            ThiefPostInput(WM_MOUSEMOVE, 0, MouseLParam());
            ThiefPostInput(WM_LBUTTONDOWN, MK_LBUTTON, MouseLParam());
            ThiefPostInput(WM_LBUTTONUP, 0, MouseLParam());
        } else if ((strcmp(command, "down") == 0 || strcmp(command, "up") == 0) &&
                   sscanf(argument, "%d %d", &x, &y) == 2) {
            int right = strstr(argument, "right") != NULL, down = command[0] == 'd';

            gMouseX = x;
            gMouseY = y;
            ThiefSetKeyState(right ? VK_RBUTTON : VK_LBUTTON, down);
            ThiefPostInput(WM_MOUSEMOVE, 0, MouseLParam());
            ThiefPostInput(right ? (down ? WM_RBUTTONDOWN : WM_RBUTTONUP) : (down ? WM_LBUTTONDOWN : WM_LBUTTONUP),
                        0, MouseLParam());
        } else if (strcmp(command, "key") == 0 || strcmp(command, "hold") == 0) {
            /* hold <key> <ms>: down for that long (key: 150 ms). */
            DWORD ms = 150;
            char *space = strcmp(command, "hold") == 0 ? strrchr(argument, ' ') : NULL;
            UINT key;

            if (space != NULL) {
                *space = 0;
                ms = (DWORD)atoi(space + 1);
            }
            key = ScriptKey(argument);

            ThiefSetKeyState((int)key, 1);
            ThiefPostInput(WM_KEYDOWN, key, KeyLParam(key, 1));
            gKeyUp = key;
            gKeyUpAt = GetTickCount() + ms;
            /* hold: the script goes on once the key is up again. */
            if (space != NULL)
                gScriptWait = gKeyUpAt + 1;
        } else if (strcmp(command, "keydown") == 0 || strcmp(command, "keyup") == 0) {
            UINT key = ScriptKey(argument);
            int down = command[3] == 'd';

            ThiefSetKeyState((int)key, down);
            ThiefPostInput(down ? WM_KEYDOWN : WM_KEYUP, key, KeyLParam(key, down));
        } else if (strcmp(command, "shot") == 0) {
            char *flag = strchr(argument, ' ');

            if (flag != NULL)
                *flag++ = 0;
            WriteShot(argument, flag != NULL && strcmp(flag, "pointer") == 0);
        } else if (gGameCommand == NULL || !gGameCommand(command, argument)) {
            ThiefLog("host script: unknown command %s", command);
        }
    }
}

static double EnvSeconds(const char *name)
{
    const char *value = getenv(name);
    return value && *value ? atof(value) : -1.0;
}

static void PumpEvents(BOOL wait)
{
    static int shotDone, escapeState;
    double now = (GetTickCount() - gStartTick) / 1000.0;
    double shotAt = EnvSeconds("THIEF_HOST_SHOT_AT"), escapeAt = EnvSeconds("THIEF_HOST_ESCAPE_AT");

    ScriptStep();
    if (shotAt >= 0 && !shotDone && now >= shotAt && getenv("THIEF_HOST_SHOT")) {
        WriteShot(getenv("THIEF_HOST_SHOT"), 0);
        shotDone = 1;
    }
    if (escapeAt >= 0 && escapeState == 0 && now >= escapeAt) {
        ThiefLog("host: Escape pressed");
        ThiefPostInput(WM_KEYDOWN, VK_ESCAPE, 0x00010001);
        escapeState = 1;
    } else if (escapeState == 1 && now >= escapeAt + 0.2) {
        ThiefPostInput(WM_KEYUP, VK_ESCAPE, 0xC0010001);
        escapeState = 2;
    }
    if (gRunMilliseconds && !gCloseSent && GetTickCount() - gStartTick >= gRunMilliseconds &&
        ThiefMainWindow()) {
        ThiefLog("host: %lu ms elapsed, closing the window", (unsigned long)gRunMilliseconds);
        if (getenv("THIEF_HOST_SHOT") && EnvSeconds("THIEF_HOST_SHOT_AT") < 0)
            WriteShot(getenv("THIEF_HOST_SHOT"), 0);
        PostMessageA(ThiefMainWindow(), WM_CLOSE, 0, 0);
        gCloseSent = 1;
    }
    if (wait) {
        /* GetMessage with an empty queue: let the clock move on. */
        struct timespec pause = {0, 1000000};
        nanosleep(&pause, NULL);
    }
}

int ThiefPlatformInitialize(void)
{
    const char *seconds = getenv("THIEF_HOST_SECONDS");

    gStartTick = GetTickCount();
    if (seconds && *seconds)
        gRunMilliseconds = (DWORD)(atof(seconds) * 1000.0);
    gpThiefPumpEvents = PumpEvents;
    gpThiefGetCursorPos = CursorPos;
    gpThiefSetCursorPos = SetPointerPos;
    if (getenv("THIEF_HOST_SCRIPT") && (gScript = fopen(getenv("THIEF_HOST_SCRIPT"), "r")) == NULL)
        ThiefLogAlways("host: script %s not found", getenv("THIEF_HOST_SCRIPT"));
    ThiefLog("Thief host build startup (root %s)", getenv("THIEF_ROOT") ? getenv("THIEF_ROOT") : ".");
    return 1;
}

void ThiefPlatformShutdown(void)
{
}

int main(void)
{
    int result;

    if (!ThiefPlatformInitialize())
        return 1;
    if (getenv("THIEF_HOST_ARGS"))
        ThiefSetCommandLine(getenv("THIEF_HOST_ARGS"));
    /* The game ends its application (appcore's AppOnExit) in an atexit
       handler it registers later, which runs first: the platform goes
       after it. */
    atexit(ThiefPlatformShutdown);
    result = WinMain((HINSTANCE)1, NULL, GetCommandLineA(), SW_SHOWNORMAL);
    ThiefLog("host: WinMain returned %d", result);
    return result;
}
