/* Thief PPC: the autotest runner (see thief_autotest.h), taken over from
 * JA2 PPC's ja2_autotest.c. It runs from the shell's event pump, which
 * the platform layer calls wherever the game polls input (PeekMessage,
 * GetAsyncKeyState in the movie loop), so it also works while a movie
 * plays.
 *
 * Script format, one command per line, '#' starts a comment:
 *
 *   wait <ms>            pause the script (game keeps running)
 *   frames <n>           pause for n pictures shown
 *   move <x> <y>         move the mouse to game picture coordinates
 *   click <x> <y> [right]
 *   down|up <x> <y> [right]  press or release a button there (drags)
 *   key <name>           SDL key name (Escape, Return, Space, Q, F1, ...);
 *                        held for 150 ms, as the movie loop polls the
 *                        key's down state
 *   hold <name> <ms>     a key held down for that long (walking, as
 *                        tools/thiefref.sh hold)
 *   keydown|keyup <name>  press or release a key and go on (a lean held
 *                        while the script takes a shot)
 *   shot <name> [pointer]  save the next picture (the game's own 640x480 or
 *                        800x600 surface, before scaling) to <name>.bmp;
 *                        with "pointer" including the software mouse
 *                        pointer (cursor.c), else without it as in thiefref
 *   mark <label>         profiler marker (profile builds) + log line
 *   log <text>           log line
 *   seed <n>             reseed the game's rand() (MSVC generator)
 *   file <windows path>  fail unless the game would find that file (the
 *                        platform's path mapping, HFS short names)
 *   trace                the logic trace on (THIEFTRACE.txt), before the game
 *                        starts to have its CGameRun::Init lines too
 *   tick <n>             pause the script until logic tick n has run, so that
 *                        the next input reaches the same tick as in the
 *                        reference
 *   timeout <s>          watchdog, quits with result=timeout (default 600)
 *   quit                 end the test and quit the game
 *
 * Other commands go to the game's handler (ThiefAutotestSetGameCommands):
 * the port's test hooks in Dark/PortDebug.cpp (goto, where), the same
 * names as tools/thiefref.sh uses for the reference.
 *
 * Screen checks (expect/waitfor in JA2) follow once the game's screens are
 * reconstructed. The end of the script behaves like "quit". */

#include "thief_autotest.h"

#include <SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "thief_platform.h"
#include "thief_prof.h"
#include "thief_trace.h"

/* The DirectDraw primary surface and its format (ddraw.cpp). */
const unsigned short *ThiefDDrawPrimary(unsigned int *width, unsigned int *height, unsigned int *pitch);
int ThiefDDrawIsRGB555(void);

#define AUTOTEST_MAX_LINES 1024
#define AUTOTEST_LINE_LENGTH 96
#define AUTOTEST_LOG_NAME "THIEFAUTOTEST.log"
#define AUTOTEST_KEY_HOLD_MS 150

static int gActive;
static int gQuit;
static char (*gLines)[AUTOTEST_LINE_LENGTH];
static int gLineCount;
static int gNextLine;
static Uint32 gStartTicks;
static Uint32 gWaitUntilTicks;
static unsigned long gWaitFrames;
static unsigned int gWaitLogicTick;
static unsigned long gFrame;
static Uint32 gTimeoutMs = 600000;
static int gFailures;
static int gShots;
static int gMouseX, gMouseY;
static SDL_Keycode gHeldKey = SDLK_UNKNOWN;
static Uint32 gReleaseTicks;
static char gPendingShot[32];
static int gPendingPointer;
static int (*gGameCommand)(const char *command, const char *argument);

static void AutotestLog(const char *format, ...)
{
    va_list arguments;
    char line[200];
    FILE *file;

    va_start(arguments, format);
    vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    ThiefLog("autotest: %s", line);
    file = fopen(AUTOTEST_LOG_NAME, "a");
    if (file != NULL) {
        fprintf(file, "t=%lu f=%lu %s\n", (unsigned long)(SDL_GetTicks() - gStartTicks), gFrame, line);
        fclose(file);
    }
}

void ThiefAutotestInit(const char *script)
{
    FILE *file;
    char line[AUTOTEST_LINE_LENGTH];

    if (script == NULL || *script == 0)
        return;
    remove(AUTOTEST_LOG_NAME);
    gStartTicks = SDL_GetTicks();
    file = fopen(script, "r");
    if (file == NULL) {
        AutotestLog("result=error script %s not found", script);
        gQuit = 1;
        return;
    }
    gLines = malloc(sizeof(*gLines) * AUTOTEST_MAX_LINES);
    if (gLines == NULL) {
        fclose(file);
        AutotestLog("result=error out of memory");
        gQuit = 1;
        return;
    }
    while (gLineCount < AUTOTEST_MAX_LINES && fgets(line, sizeof(line), file) != NULL) {
        char *text = line;
        char *end;

        while (*text == ' ' || *text == '\t')
            ++text;
        end = text + strlen(text);
        while (end > text && (end[-1] == '\r' || end[-1] == '\n' || end[-1] == ' ' || end[-1] == '\t'))
            --end;
        *end = 0;
        if (*text == 0 || *text == '#')
            continue;
        strcpy(gLines[gLineCount++], text);
    }
    fclose(file);
    gActive = 1;
    AutotestLog("start script=%s commands=%d", script, gLineCount);
}

int ThiefAutotestActive(void)
{
    return gActive;
}

int ThiefAutotestShouldQuit(void)
{
    return gQuit;
}

static void PushMouseMotion(int x, int y)
{
    SDL_Event event;

    memset(&event, 0, sizeof(event));
    event.type = SDL_MOUSEMOTION;
    event.motion.x = x;
    event.motion.y = y;
    event.motion.xrel = x - gMouseX;
    event.motion.yrel = y - gMouseY;
    gMouseX = x;
    gMouseY = y;
    SDL_PushEvent(&event);
}

static void PushMouseButton(Uint32 type, Uint8 button, int x, int y)
{
    SDL_Event event;

    memset(&event, 0, sizeof(event));
    event.type = type;
    event.button.button = button;
    event.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
    event.button.clicks = 1;
    event.button.x = x;
    event.button.y = y;
    SDL_PushEvent(&event);
}

static void PushKey(Uint32 type, SDL_Keycode key)
{
    SDL_Event event;

    memset(&event, 0, sizeof(event));
    event.type = type;
    event.key.state = type == SDL_KEYDOWN ? SDL_PRESSED : SDL_RELEASED;
    event.key.keysym.sym = key;
    event.key.keysym.scancode = SDL_GetScancodeFromKey(key);
    SDL_PushEvent(&event);
}

/* The game picture as a bottom-up 24-bit BMP (RGB565 or RGB555 source). */
static int SaveShot(const char *path)
{
    unsigned int width, height, pitch, x, y;
    const unsigned short *pixels = ThiefDDrawPrimary(&width, &height, &pitch);
    unsigned long rowBytes, size;
    int rgb555 = ThiefDDrawIsRGB555();
    unsigned char header[54], *row;
    FILE *file;

    if (pixels == NULL)
        return 0;
    rowBytes = (width * 3 + 3) & ~3UL;
    size = 54 + rowBytes * height;
    memset(header, 0, sizeof(header));
    header[0] = 'B';
    header[1] = 'M';
    ThiefWriteLE32(header + 2, (unsigned int)size);
    ThiefWriteLE32(header + 10, 54);
    ThiefWriteLE32(header + 14, 40);
    ThiefWriteLE32(header + 18, width);
    ThiefWriteLE32(header + 22, height);
    ThiefWriteLE16(header + 26, 1);
    ThiefWriteLE16(header + 28, 24);
    ThiefWriteLE32(header + 34, (unsigned int)(rowBytes * height));
    row = (unsigned char *)calloc(1, rowBytes);
    file = row ? fopen(path, "wb") : NULL;
    if (file == NULL) {
        free(row);
        return 0;
    }
    fwrite(header, 1, sizeof(header), file);
    for (y = height; y-- > 0;) {
        const unsigned short *from = (const unsigned short *)((const unsigned char *)pixels + y * pitch);
        for (x = 0; x < width; ++x) {
            unsigned short p = from[x];
            unsigned r, g, b;

            if (rgb555) {
                r = (p >> 10) & 0x1F;
                g = (p >> 4) & 0x3E; /* 5 bits widened to the 6-bit scale */
                g |= g >> 5;
            } else {
                r = (p >> 11) & 0x1F;
                g = (p >> 5) & 0x3F;
            }
            b = p & 0x1F;
            row[x * 3] = (unsigned char)((b << 3) | (b >> 2));
            row[x * 3 + 1] = (unsigned char)((g << 2) | (g >> 4));
            row[x * 3 + 2] = (unsigned char)((r << 3) | (r >> 2));
        }
        fwrite(row, 1, rowBytes, file);
    }
    fclose(file);
    free(row);
    return 1;
}

static void TakeShot(const char *name)
{
    char path[32];

    /* HFS names are limited to 31 characters. */
    snprintf(path, sizeof(path), "%.27s.bmp", name);
    if (!SaveShot(path)) {
        ++gFailures;
        AutotestLog("FAIL shot %s", path);
        return;
    }
    ++gShots;
    AutotestLog("shot %s", path);
}

int ThiefAutotestShotPending(void)
{
    return gActive && gPendingShot[0];
}

int ThiefAutotestWantsPointer(void)
{
    return gActive && gPendingShot[0] && gPendingPointer;
}

void ThiefAutotestPresented(void)
{
    if (!gActive)
        return;
    ++gFrame;
    if (gWaitFrames > 0)
        --gWaitFrames;
    if (gPendingShot[0]) {
        TakeShot(gPendingShot);
        gPendingShot[0] = 0;
    }
}

static void Finish(const char *reason)
{
    AutotestLog("result=%s failures=%d shots=%d frames=%lu",
                gFailures == 0 && strcmp(reason, "done") == 0 ? "pass" : reason, gFailures, gShots, gFrame);
    ThiefTraceFlush();
    gActive = 0;
    gQuit = 1;
}

/* Runs one command. Returns 1 when the script must yield. */
static int RunCommand(char *line)
{
    char *command = strtok(line, " \t");
    char *argument = strtok(NULL, "");
    int x = 0, y = 0;
    char extra[16] = "";

    while (argument != NULL && (*argument == ' ' || *argument == '\t'))
        ++argument;
    if (argument == NULL)
        argument = "";
    if (strcmp(command, "wait") == 0) {
        gWaitUntilTicks = SDL_GetTicks() + (Uint32)strtoul(argument, NULL, 10);
        return 1;
    }
    if (strcmp(command, "trace") == 0) {
        ThiefTraceOpen();
        return 0;
    }
    if (strcmp(command, "tick") == 0) {
        gWaitLogicTick = (unsigned int)strtoul(argument, NULL, 10);
        return 1;
    }
    if (strcmp(command, "frames") == 0) {
        gWaitFrames = strtoul(argument, NULL, 10);
        return 1;
    }
    if (strcmp(command, "move") == 0 && sscanf(argument, "%d %d", &x, &y) == 2) {
        ThiefShellGameToWindow(&x, &y);
        PushMouseMotion(x, y);
        return 1;
    }
    if (strcmp(command, "click") == 0 && sscanf(argument, "%d %d %15s", &x, &y, extra) >= 2) {
        Uint8 button = strcmp(extra, "right") == 0 ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;

        AutotestLog("click %d,%d", x, y);
        ThiefShellGameToWindow(&x, &y);
        PushMouseMotion(x, y);
        PushMouseButton(SDL_MOUSEBUTTONDOWN, button, x, y);
        PushMouseButton(SDL_MOUSEBUTTONUP, button, x, y);
        return 1;
    }
    if ((strcmp(command, "down") == 0 || strcmp(command, "up") == 0) &&
        sscanf(argument, "%d %d %15s", &x, &y, extra) >= 2) {
        Uint8 button = strcmp(extra, "right") == 0 ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;

        AutotestLog("%s %d,%d", command, x, y);
        ThiefShellGameToWindow(&x, &y);
        PushMouseMotion(x, y);
        PushMouseButton(command[0] == 'd' ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP, button, x, y);
        return 1;
    }
    if (strcmp(command, "keydown") == 0 || strcmp(command, "keyup") == 0) {
        SDL_Keycode key = SDL_GetKeyFromName(argument);

        if (key == SDLK_UNKNOWN) {
            ++gFailures;
            AutotestLog("FAIL unknown key name '%s'", argument);
            return 0;
        }
        PushKey(command[3] == 'd' ? SDL_KEYDOWN : SDL_KEYUP, key);
        AutotestLog("%s %s", command, argument);
        return 0;
    }
    if (strcmp(command, "key") == 0 || strcmp(command, "hold") == 0) {
        char *space = strcmp(command, "hold") == 0 ? strrchr(argument, ' ') : NULL;
        Uint32 ms = AUTOTEST_KEY_HOLD_MS;
        SDL_Keycode key;

        if (space != NULL) {
            *space = 0;
            ms = (Uint32)atoi(space + 1);
        }
        key = SDL_GetKeyFromName(argument);

        if (key == SDLK_UNKNOWN) {
            ++gFailures;
            AutotestLog("FAIL unknown key name '%s'", argument);
            return 0;
        }
        PushKey(SDL_KEYDOWN, key);
        gHeldKey = key;
        gReleaseTicks = SDL_GetTicks() + ms;
        AutotestLog("%s %s %lu", command, argument, (unsigned long)ms);
        return 1;
    }
    if (strcmp(command, "shot") == 0) {
        char *flag;

        snprintf(gPendingShot, sizeof(gPendingShot), "%s", argument);
        gPendingPointer = 0;
        if ((flag = strchr(gPendingShot, ' ')) != NULL) {
            *flag++ = 0;
            gPendingPointer = strcmp(flag, "pointer") == 0;
        }
        /* Taken when the next picture is shown. */
        gWaitFrames = 1;
        return 1;
    }
    if (strcmp(command, "mark") == 0) {
        THIEF_PROF_MARK(argument);
        AutotestLog("mark %s", argument);
        return 0;
    }
    if (strcmp(command, "log") == 0) {
        AutotestLog("log %s", argument);
        return 0;
    }
    if (strcmp(command, "seed") == 0) {
        ThiefSrand((unsigned int)strtoul(argument, NULL, 10));
        AutotestLog("seed %s", argument);
        return 0;
    }
    if (strcmp(command, "file") == 0) {
        long size = ThiefFileSize(argument);
        if (size < 0) {
            ++gFailures;
            AutotestLog("FAIL file %s not found", argument);
        } else {
            AutotestLog("ok file %s (%ld bytes)", argument, size);
        }
        return 0;
    }
    if (strcmp(command, "timeout") == 0) {
        gTimeoutMs = (Uint32)strtoul(argument, NULL, 10) * 1000;
        return 0;
    }
    if (strcmp(command, "quit") == 0) {
        gNextLine = gLineCount;
        return 1;
    }
    if (gGameCommand != NULL && gGameCommand(command, argument)) {
        AutotestLog("%s %s", command, argument);
        return 0;
    }
    ++gFailures;
    AutotestLog("FAIL bad command '%s %s'", command, argument);
    return 0;
}

void ThiefAutotestSetGameCommands(int (*handler)(const char *command, const char *argument))
{
    gGameCommand = handler;
}

void ThiefAutotestStep(void)
{
    if (!gActive)
        return;
    if (gHeldKey != SDLK_UNKNOWN) {
        if ((Sint32)(SDL_GetTicks() - gReleaseTicks) < 0)
            return;
        PushKey(SDL_KEYUP, gHeldKey);
        gHeldKey = SDLK_UNKNOWN;
        return;
    }
    if (SDL_GetTicks() - gStartTicks > gTimeoutMs) {
        Finish("timeout");
        return;
    }
    if (gWaitFrames > 0)
        return;
    if (gWaitLogicTick != 0) {
        if (g_nThiefLogicTick < gWaitLogicTick)
            return;
        gWaitLogicTick = 0;
    }
    if (gWaitUntilTicks != 0) {
        if ((Sint32)(SDL_GetTicks() - gWaitUntilTicks) < 0)
            return;
        gWaitUntilTicks = 0;
    }
    while (gNextLine < gLineCount) {
        char line[AUTOTEST_LINE_LENGTH];

        strcpy(line, gLines[gNextLine++]);
        if (RunCommand(line))
            return;
    }
    Finish("done");
}

void ThiefAutotestShutdown(void)
{
    if (gActive)
        Finish("interrupted");
    free(gLines);
    gLines = NULL;
}
