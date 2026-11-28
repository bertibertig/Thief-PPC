// Thief PPC: stand-ins for the game mode's screen manager, camera and
// scene, and for the game shell (UnportedGame.h). The loop's clients
// (scrnloop.cpp, plyrloop.cpp, rendloop.cpp) call them where the original
// calls scrnman.cpp, camera.c and cam_render_scene.
//
// The screen: the game mode's size (game_screen_size) and renderer
// (game_hardware: lgd3d on RAVE, else the software portal renderer) are
// set when the mode starts and undone when it ends. The software renderer
// draws into an offscreen surface that is copied to the primary at the
// frame's end; lgd3d shows the frame itself (the picture comes back into
// the surface only for a screenshot).
//
// The camera: at the player's eye, which the physics moves
// (phcore.cpp). A goto (the test hooks) or the start position puts the
// player there. With the test hooks' fly command (or ppc_fly) the camera
// flies freely through walls: W/A/S/D and the arrows move, Space/C or R/F
// rise and fall, Shift is faster, the mouse looks.
//
// Port additions: ppc_renderer (Ctrl+Option+R, the autotest's renderer
// command) switches the renderer between two frames; bench N turns the
// camera once in N frames and logs the average; the frame's numbers are
// logged after each goto and every 64 frames.

#include "UnportedGame.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "dsound.h"
#include "win32.h"

#include "aggmemb.h"
#include "animlgt.h"
#include "appagg.h"
#include "command.h"
#include "config.h"
#include "gen_bind.h"
#include "gshelapi.h"
#include "headmove.h"
#include "litprop.h"
#include "loopapi.h"
#include "medmotn.h"
#include "objpos.h"
#include "phmod.h"
#include "playrobj.h"
#include "plyrloop.h"
#include "portal.h"
#include "PortDebug.h"
#include "simtime.h"
#include "thief_platform.h"
#include "UnportedInput.h"

#define BOOT_WIDTH 640
#define BOOT_HEIGHT 480

static IDirectDraw *s_pDirectDraw;
static IDirectDrawSurface *s_pPrimary;
static IDirectDrawSurface **s_ppPrimary = &s_pPrimary;
static IDirectSound *s_pDirectSound;
static IDirectDrawSurface *s_pOffscreen;
static int s_nGameWidth = BOOT_WIDTH, s_nGameHeight = BOOT_HEIGHT;
static int s_bGameMode, s_bHardware;
// The draw canvas while locked; a picture to copy at the frame's end.
static DDSURFACEDESC s_Canvas;
static int s_bCanvasLocked, s_bBlit;
// The camera's goto serial; the frame after a goto is logged.
static ulong s_nSerial = (ulong)-1;
static int s_bLogFrame = TRUE;
// The frame log and bench numbers.
static ulong s_nFrames, s_nFrameTime, s_nBenchTime;
static int s_nBenchCells, s_nBenchPolys, s_nBenchSurfaces;

void UnportedGameDisplay(IDirectDraw **directDraw, IDirectDrawSurface **primary)
{
    *directDraw = s_pDirectDraw;
    *primary = s_pPrimary;
}

int UnportedGameModeRuns(void)
{
    return s_bGameMode;
}

// ---------------------------------------------------------------- shell

// The game's window: Escape (and the stand-in screens' click) quits.
static LRESULT CALLBACK GameWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE)
            PostMessageA(window, WM_CLOSE, 0, 0);
        return 0;
    case WM_LBUTTONDOWN:
        // A click closes the stand-in screens, not the game mode.
        if (!UnportedGameModeRuns())
            PostMessageA(window, WM_CLOSE, 0, 0);
        return 0;
    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wParam, lParam);
}

// The window and the display (wgshell.cpp's window, the display device's
// 16-bit 640x480 screen and its primary surface, DirectSound): the front
// end's panels draw 16-bit (UnportedMenu.cpp); the game mode sets its own
// size.
static void CreateDisplay(void)
{
    WNDCLASSA windowClass;
    HWND window;
    DDSURFACEDESC desc;

    memset(&windowClass, 0, sizeof(windowClass));
    windowClass.lpfnWndProc = GameWindowProc;
    windowClass.lpszClassName = "Thief";
    RegisterClassA(&windowClass);
    window = CreateWindowExA(0, "Thief", "Thief", WS_POPUP, 0, 0, BOOT_WIDTH, BOOT_HEIGHT, NULL, NULL, NULL, NULL);
    if (DirectDrawCreate(NULL, &s_pDirectDraw, NULL) != DD_OK) {
        ThiefLogAlways("boot: no DirectDraw");
        return;
    }
    s_pDirectDraw->SetCooperativeLevel(window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
    s_pDirectDraw->SetDisplayMode(BOOT_WIDTH, BOOT_HEIGHT, 16, 0, 0);
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    if (s_pDirectDraw->CreateSurface(&desc, &s_pPrimary, NULL) != DD_OK)
        ThiefLogAlways("boot: no primary surface");
    if (DirectSoundCreate(NULL, &s_pDirectSound, NULL) == DS_OK)
        s_pDirectSound->SetCooperativeLevel(window, DSSCL_PRIORITY);
}

static void DestroyDisplay(void)
{
    SafeRelease(s_pDirectSound);
    SafeRelease(s_pPrimary);
    SafeRelease(s_pDirectDraw);
}

// cWinGameShell (wgshell.cpp) in the part the loop uses: PumpEvents hands
// the window messages to the ui's stand-in and the window, and ends the
// loop's modes on WM_QUIT (the application's quit).
class cStandInGameShell : public IGameShell {
public:
    cStandInGameShell(IUnknown *outer) : m_pOuter(outer) {}
    virtual ~cStandInGameShell() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual void BeginFrame() {}
    virtual void EndFrame() {}
    virtual HRESULT BringToFront() { return S_OK; }
    virtual HRESULT Obsolete1() { return E_FAIL; }
    virtual void PumpEvents(int)
    {
        MSG message;
        ILoop *loop;

        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                loop = AppGetObj(ILoop);
                loop->EndAllModes(0);
                SafeRelease(loop);
                return;
            }
            UnportedInputMessage(&message);
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
    }
    virtual int DisplayLock() { return TRUE; }
    virtual int DisplayUnlock() { return TRUE; }
    virtual void DisplayFlush() {}
    virtual ulong GetTimerTick() { return GetTickCount(); }
    virtual void SetTimer(ulong) {}
    virtual int ShowHelp(const char *, uint, ulong) { return FALSE; }
    virtual int SetOSCursor(sGrBitmap *, const Point *) { return FALSE; }
    virtual int ShowOSCursor(int) { return FALSE; }
    virtual void SetCursorCallback(tGSCursorCallbackFunc) {}
    virtual int Exec(const char *) { return FALSE; }
    virtual int SetFlags(int) { return 0; }
    virtual int GetFlags(int *flags)
    {
        *flags = 0;
        return 0;
    }

    static HRESULT ControlRelease(void *shell)
    {
        DestroyDisplay();
        delete (cStandInGameShell *)shell;
        return S_OK;
    }

private:
    IUnknown *m_pOuter;
};

void UnportedGameShellCreate(void)
{
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);
    cStandInGameShell *shell = new cStandInGameShell(outer);
    sAggAddInfo info;

    CreateDisplay();

    info.pID = &IID_IGameShell;
    info.pszName = "IID_IGameShell";
    info.pAggregated = shell;
    info.pControl = CreateComplexAggregateControl(shell, cStandInGameShell::ControlRelease, NULL, NULL, NULL, NULL, NULL);
    info.controlPriority = 0x4000;
    info.pControlConstraints = NULL;
    AddToAggregate(outer, &info, 1);
    info.pControl->Release();
    SafeRelease(outer);
}

// ---------------------------------------------------------------- renderer switch

enum { kRendererKeep = -1, kRendererSoftware, kRendererHardware, kRendererToggle };
static int s_nRendererRequest = kRendererKeep;

static void RendererCommand(const char *arg)
{
    while (arg != NULL && *arg == ' ')
        ++arg;
    if (arg == NULL || *arg == '\0' || strncmp(arg, "toggle", 6) == 0)
        s_nRendererRequest = kRendererToggle;
    else if (strncmp(arg, "software", 8) == 0 || strcmp(arg, "0") == 0)
        s_nRendererRequest = kRendererSoftware;
    else if (strncmp(arg, "hardware", 8) == 0 || strcmp(arg, "1") == 0)
        s_nRendererRequest = kRendererHardware;
    else
        ThiefLogAlways("ppc_renderer: %s? (toggle, software or hardware)", arg);
}

static Command s_portCommands[] = {
    { "ppc_renderer", FUNC_STRING, (void *)RendererCommand,
      "port: switch the renderer (toggle, software, hardware)", 0 },
};

void UnportedGameCommandsInit(void)
{
    // The binder lowers the command in place.
    char bind[] = "bind r+alt+ctrl ppc_renderer";
    ulong context;

    COMMANDS(s_portCommands, HK_ALL);
    g_pInputBinder->GetContext(&context);
    g_pInputBinder->SetContext(1, FALSE);
    g_pInputBinder->ProcessCmd(bind);
    g_pInputBinder->SetContext(context, FALSE);
}

int UnportedRendererCommand(const char *arg)
{
    RendererCommand(arg);
    return TRUE;
}

// ---------------------------------------------------------------- screen

// The display in a width x height 16-bit mode with a new primary surface
// (the display device's SetMode).
static int SetScreenMode(int width, int height)
{
    DDSURFACEDESC desc;

    if (*s_ppPrimary != NULL)
        (*s_ppPrimary)->Release();
    *s_ppPrimary = NULL;
    s_pDirectDraw->SetDisplayMode(width, height, 16, 0, 0);
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    return s_pDirectDraw->CreateSurface(&desc, s_ppPrimary, NULL) == DD_OK;
}

// ScrnModeGetConfig (scrnmode.cpp): game_screen_size "width,height" (or
// with a blank). The port takes 640x480, 800x600 and 1024x768, in both
// renderers; anything else stays 640x480.
static void GameScreenSize(int *width, int *height)
{
    char value[32];
    int w = 0, h = 0;

    *width = BOOT_WIDTH;
    *height = BOOT_HEIGHT;
    if (!config_get_raw("game_screen_size", value, sizeof(value)))
        return;
    if (sscanf(value, "%d , %d", &w, &h) != 2 && sscanf(value, "%d %d", &w, &h) != 2)
        return;
    if ((w == 640 && h == 480) || (w == 800 && h == 600) || (w == 1024 && h == 768)) {
        *width = w;
        *height = h;
    } else {
        ThiefLogAlways("boot: game_screen_size %dx%d is not supported, using %dx%d", w, h, BOOT_WIDTH, BOOT_HEIGHT);
    }
}

static int HardwareInit(void)
{
    return portal_lgd3d_init(s_nGameWidth, s_nGameHeight, !config_get_raw("ppc_no_zbuffer", NULL, 0));
}

static void HardwareTerm(void)
{
    portal_lgd3d_term();
    ThiefDDrawInvalidate();
    s_bHardware = FALSE;
}

void ScrnStandInSetMode(void)
{
    DDSURFACEDESC desc;
    char hardwareValue[16];

    if (s_bGameMode || s_pDirectDraw == NULL)
        return;
    GameScreenSize(&s_nGameWidth, &s_nGameHeight);
    if ((s_nGameWidth != BOOT_WIDTH || s_nGameHeight != BOOT_HEIGHT) && !SetScreenMode(s_nGameWidth, s_nGameHeight)) {
        s_nGameWidth = BOOT_WIDTH;
        s_nGameHeight = BOOT_HEIGHT;
        SetScreenMode(s_nGameWidth, s_nGameHeight);
    }
    ThiefLogAlways("boot: game screen %dx%d", s_nGameWidth, s_nGameHeight);
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    desc.dwWidth = s_nGameWidth;
    desc.dwHeight = s_nGameHeight;
    if (*s_ppPrimary == NULL || PortDebugCamera() == NULL ||
        s_pDirectDraw->CreateSurface(&desc, &s_pOffscreen, NULL) != DD_OK ||
        !portal_render_init(s_nGameWidth, s_nGameHeight, ThiefDDrawIsRGB555())) {
        ThiefLogAlways("boot: no renderer (palette, camera or surface missing)");
        s_pOffscreen = NULL;
    }
    // ScrnModeGetConfig (scrnmode.cpp): game_hardware chooses lgd3d. Port:
    // only when it is set and not 0, until the RAVE renderer is accepted
    // (the original's default is hardware); without a usable engine the
    // software renderer stays, as on a PC without Direct3D.
    s_bHardware = FALSE;
    if (s_pOffscreen != NULL && config_get_raw("game_hardware", hardwareValue, sizeof(hardwareValue)) &&
        atoi(hardwareValue) != 0)
        s_bHardware = HardwareInit();
    ThiefLogAlways("boot: game mode: %s renderer, %s (W/A/S/D and arrows move, mouse looks, Shift creeps), "
                   "Escape quits", s_bHardware ? "hardware (lgd3d on RAVE)" : "software",
                   PortDebugFly() ? "free camera" : "player");
    s_bGameMode = TRUE;
    SetCursorPos(s_nGameWidth / 2, s_nGameHeight / 2);
    s_nRendererRequest = kRendererKeep;
}

void ScrnStandInTerm(void)
{
    if (!s_bGameMode)
        return;
    if (s_bHardware)
        HardwareTerm();
    if (s_pOffscreen != NULL)
        s_pOffscreen->Release();
    s_pOffscreen = NULL;
    if (s_nGameWidth != BOOT_WIDTH || s_nGameHeight != BOOT_HEIGHT) {
        s_nGameWidth = BOOT_WIDTH;
        s_nGameHeight = BOOT_HEIGHT;
        SetScreenMode(BOOT_WIDTH, BOOT_HEIGHT);
    }
    s_bGameMode = FALSE;
}

void ScrnStandInGetSize(short *width, short *height)
{
    *width = (short)s_nGameWidth;
    *height = (short)s_nGameHeight;
}

// The frame's start: ppc_renderer's switch; without a usable RAVE engine
// the software renderer stays.
void ScrnStartFrame(void)
{
    int want;

    if (s_nRendererRequest == kRendererKeep || s_pOffscreen == NULL)
        return;
    want = s_nRendererRequest == kRendererToggle ? !s_bHardware : s_nRendererRequest == kRendererHardware;
    s_nRendererRequest = kRendererKeep;
    if (want && !s_bHardware) {
        s_bHardware = HardwareInit();
        ThiefLogAlways("renderer: %s", s_bHardware ? "hardware (lgd3d on RAVE)" : "no RAVE engine, software stays");
    } else if (!want && s_bHardware) {
        HardwareTerm();
        ThiefLogAlways("renderer: software");
    }
}

// The frame's end: the software picture to the screen (lgd3d has shown
// its own); test hooks' frame delay.
void ScrnEndFrame(void)
{
    if (s_bBlit)
        (*s_ppPrimary)->BltFast(0, 0, s_pOffscreen, NULL, DDBLTFAST_WAIT);
    else if (s_bHardware)
        ThiefShellHardwareFrame();
    s_bBlit = FALSE;
    if (s_pOffscreen == NULL)
        Sleep(10);
    if (PortDebugFrameMs() > 0)
        Sleep(PortDebugFrameMs());
}

static int LockCanvas(void)
{
    memset(&s_Canvas, 0, sizeof(s_Canvas));
    s_Canvas.dwSize = sizeof(s_Canvas);
    s_bCanvasLocked = s_pOffscreen != NULL && s_pOffscreen->Lock(NULL, &s_Canvas, 0, NULL) == DD_OK;
    return s_bCanvasLocked;
}

static void UnlockCanvas(void)
{
    if (s_bCanvasLocked)
        s_pOffscreen->Unlock(NULL);
    s_bCanvasLocked = FALSE;
}

// lgd3d draws to the screen; nothing is drawn on the canvas yet in
// hardware mode (the overlays are not reconstructed).
void ScrnLockDrawCanvas(void)
{
    if (!s_bHardware)
        LockCanvas();
}

void ScrnUnlockDrawCanvas(void)
{
    if (!s_bHardware)
        UnlockCanvas();
}

// ---------------------------------------------------------------- camera

static int KeyDown(int key)
{
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}

#define MOUSE_DEGREES_PER_PIXEL 0.25f

// The free camera's turning and looking (dt in seconds).
static void LookInput(float *heading, float *pitch, float dt)
{
    POINT pointer;

    if (KeyDown(VK_LEFT))
        *heading += 90.0f * dt;
    if (KeyDown(VK_RIGHT))
        *heading -= 90.0f * dt;
    if (KeyDown(VK_PRIOR))
        *pitch -= 60.0f * dt;
    if (KeyDown(VK_NEXT))
        *pitch += 60.0f * dt;
    if (KeyDown(VK_END))
        *pitch = 0;
    // Mouse look: the pointer's way from the middle, then back there.
    if (GetCursorPos(&pointer) && (pointer.x != s_nGameWidth / 2 || pointer.y != s_nGameHeight / 2)) {
        *heading -= (pointer.x - s_nGameWidth / 2) * MOUSE_DEGREES_PER_PIXEL;
        *pitch += (pointer.y - s_nGameHeight / 2) * MOUSE_DEGREES_PER_PIXEL;
        SetCursorPos(s_nGameWidth / 2, s_nGameHeight / 2);
    }
    if (*pitch > 89.0f)
        *pitch = 89.0f;
    if (*pitch < -89.0f)
        *pitch = -89.0f;
    while (*heading >= 360.0f)
        *heading -= 360.0f;
    while (*heading < 0.0f)
        *heading += 360.0f;
}

// One frame's movement of the free camera (dt in seconds).
static void MoveCamera(sPortDebugCamera *camera, float dt)
{
    const float toRad = 3.14159265f / 180.0f;
    float speed = KeyDown(VK_SHIFT) ? 40.0f : 15.0f, walk = 0, strafe = 0, rise = 0, ch, sh;

    LookInput(&camera->heading, &camera->pitch, dt);
    // With Ctrl or Alt held the letters are commands (Ctrl+Alt+R), not
    // movement.
    if (KeyDown(VK_CONTROL) || KeyDown(VK_MENU))
        return;
    if (KeyDown(VK_UP) || KeyDown('W'))
        walk += speed * dt;
    if (KeyDown(VK_DOWN) || KeyDown('S'))
        walk -= speed * dt;
    if (KeyDown('A'))
        strafe += speed * dt;
    if (KeyDown('D'))
        strafe -= speed * dt;
    if (KeyDown(VK_SPACE) || KeyDown('R'))
        rise += speed * dt;
    if (KeyDown('C') || KeyDown('F'))
        rise -= speed * dt;
    ch = (float)cos(camera->heading * toRad);
    sh = (float)sin(camera->heading * toRad);
    // Heading 0 looks along +x, +y is to the left.
    camera->pos.x += walk * ch - strafe * sh;
    camera->pos.y += walk * sh + strafe * ch;
    camera->pos.z += rise;
}

void UnportedCameraFrame(void)
{
    sPortDebugCamera camera;
    ulong serial = PortDebugCameraSerial();
    mxs_vector pos;
    mxs_angvec ang;

    // The player's client runs in every mode: no camera before a mission.
    if (PortDebugCamera() == NULL)
        return;
    camera = *PortDebugCamera();

    // A goto or the start puts the player there: its eye at the camera.
    if (serial != s_nSerial) {
        s_nSerial = serial;
        s_bLogFrame = TRUE;
        if (!PortDebugFly() && gPlayerObj != OBJ_NULL) {
            mxs_vector at = camera.pos;
            mxs_angvec fac = { 0, 0, 0 };

            // 0.05 higher: a foot exactly on the floor's plane would not
            // hit it and sink until the knee does.
            at.z -= PLAYER_HEAD_POS + PlayerGetEyeOffset().z - 0.05f;
            fac.tz = (mxs_ang)(long)floorf(camera.heading * (65536.0f / 360.0f) + 0.5f);
            ObjPosUpdate(gPlayerObj, &at, &fac);
            PhysCreateDefaultPlayer(at, camera.heading);
            g_pPlayerModel->headPitch = camera.pitch;
            headmoveKeyboardReset();
            PhysZeroRotationalVelocity();
            PlayerModeReset();
            PlayerMotionReset();
            PlayerMovementReset();
            UpdatePlayerSpeed();
            return;
        }
    }
    if (PortDebugFly() || g_pPlayerModel == NULL) {
        MoveCamera(&camera, GetSimFrameTime() * 0.001f);
    } else {
        CameraGetLocation(gPlayerCam, &pos, &ang);
        camera.pos = pos;
        camera.heading = ang.tz * (360.0f / 65536.0f);
        camera.pitch = (short)ang.ty * (360.0f / 65536.0f);
        camera.bank = (short)ang.tx * (360.0f / 65536.0f);
    }
    // GetAsyncKeyState pumps the events, and with them the autotest: a goto
    // that came in meanwhile wins (the next frame places it).
    if (PortDebugCameraSerial() != serial)
        return;
    if (memcmp(&camera, PortDebugCamera(), sizeof(camera)) != 0)
        PortDebugMoveCamera(&camera);
}

// ---------------------------------------------------------------- scene

void CamRenderScene(void)
{
    sPortDebugCamera camera;
    sPortalStats stats;
    ulong start, frameMs = GetSimFrameTime();
    int bench, benchTotal, capture;
    ushort *pixels;

    if (s_pOffscreen == NULL)
        return;
    camera = *PortDebugCamera();
    // bench N: a whole turn in N frames.
    if ((bench = PortDebugBenchFrames(&benchTotal)) > 0) {
        camera.heading += 360.0f / benchTotal;
        if (!PortDebugFly() && g_pPlayerModel != NULL)
            g_pPlayerModel->heading = camera.heading;
        if (bench == benchTotal)
            s_nBenchTime = s_nBenchCells = s_nBenchPolys = s_nBenchSurfaces = 0;
        PortDebugMoveCamera(&camera);
    }
    // lgd3d shows the frame; its picture comes into the surface only for
    // a screenshot.
    capture = !s_bHardware || ThiefShellWantsPicture();
    if (s_bHardware && capture)
        LockCanvas();
    if (capture && !s_bCanvasLocked)
        return;
    pixels = capture ? (ushort *)s_Canvas.lpSurface : NULL;
    start = GetTickCount();
    // update_terrain_animation (portal.c): the media, then the lights.
    MedMoUpdateCellMotion((long)frameMs);
    ObjAnimLightFrameUpdate((long)frameMs);
    rendobj_update(GetSimTime());
    portal_render_scene((const sPortalCamera *)&camera, pixels, (int)s_Canvas.lPitch, &stats);
    if (s_bHardware && capture)
        UnlockCanvas();
    s_bBlit = capture;
    s_nFrameTime += GetTickCount() - start;
    ++s_nFrames;
    if (bench > 0) {
        s_nBenchTime += GetTickCount() - start;
        s_nBenchCells += stats.cells;
        s_nBenchPolys += stats.polys;
        s_nBenchSurfaces += stats.surfaces;
        PortDebugBenchFrame();
        if (bench == 1)
            ThiefLogAlways("bench: %d frames, average %lu ms (%.1f fps), %d cells, %d polygons, %d surfaces built per "
                           "frame", benchTotal, s_nBenchTime / benchTotal,
                           s_nBenchTime ? benchTotal * 1000.0 / s_nBenchTime : 0.0, s_nBenchCells / benchTotal,
                           s_nBenchPolys / benchTotal, s_nBenchSurfaces / benchTotal);
    }
    if (s_bLogFrame || (s_nFrames & 63) == 0)
        ThiefLogAlways("render: frame %lu in %lu ms (avg %lu): cell %d, %d cells, %d polygons, %d objects, %d surfaces "
                       "built, camera %.2f %.2f %.2f %.1f %.1f", s_nFrames, (unsigned long)(GetTickCount() - start),
                       s_nFrameTime / s_nFrames, stats.cell, stats.cells, stats.polys, stats.objects, stats.surfaces,
                       camera.pos.x, camera.pos.y, camera.pos.z, camera.heading, camera.pitch);
    s_bLogFrame = FALSE;
}
