// Thief PPC: stand-ins for what is not reconstructed yet.
//
// WinMain (x:\prj\tech\winsrc\entrywin\entrywin.cpp, Dromed.exe 0x00652A60)
// calls _AppMain (appcore), which builds the application aggregate and
// every engine system (CoreEngineCreateObjects, init.cpp 0x0041C5A0:
// application, display device, game shell, resource and loop managers,
// ...), then runs the loop. Until those are reconstructed, this WinMain
// reads the config (CoreEngineCreateObjects' config part), sets the 16-bit
// 640x480 screen up and walks the mission loop's first states
// (drkmislp.cpp cMissionLoopClient::OnFrame): the intro movie unless
// skip_intro, the main menu and New Game screen (stand-in in
// UnportedMenu.cpp, drawn from res\intrface.crf), the mission's flags
// from MISSFLAG.STR and its briefing movie (movie.cpp through the
// platform movie player), then the mission (UnportedMission.cpp: world
// rep, textures and player start through the reconstructed loaders),
// drawn by the software portal renderer from a free camera. ppc_mission
// (PortDebug.h) goes straight to a mission.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ddraw.h"
#include "dsound.h"
#include "win32.h"

#include "cfgtool.h"
#include "config.h"
#include "drkinit.h"
#include "filestrm.h"
#include "init.h"
#include "movie.h"
#include "phmod.h"
#include "headmove.h"
#include "command.h"
#include "event.h"
#include "gen_bind.h"
#include "UnportedInput.h"
#include "litprop.h"
#include "medmotn.h"
#include "simtime.h"
#include "thief_platform.h"
#include "portal.h"
#include "PortDebug.h"
#include "storezip.h"
#include "texmem.h"
#include "UnportedMenu.h"
#include "UnportedMission.h"
#include "UnportedProps.h"

#include "appagg.h"
#include "appcore.h"
#include "dispatch.h"
#include "drkdiff.h"
#include "filevar.h"
#include "iobjsys.h"
#include "linkman.h"
#include "loopapi.h"
#include "objloop.h"
#include "quesloop.h"
#include "questapi.h"
#include "traitman.h"
#include "trcache.h"

HRESULT PropertyManagerCreate();

#define BOOT_WIDTH 640
#define BOOT_HEIGHT 480

// drkinit.c 0x005923A0 (CreateDark: CreateDarkStuff, the damage model,
// inventory, AI services) is not reconstructed yet.
extern "C" void CreateDark(void)
{
    ThiefLogAlways("boot: CreateDark (not reconstructed)");
}

DEFINE_LG_GUID(LOOPMODE_StandInBase, 0x321);

// CoreEngineCreateObjects' database part (Dromed.exe 0x0041C5A0, in its
// order: the loop manager, then the property, link and trait managers,
// the object system, the donor cache, the quest data), the aggregate's
// init, and the property modules' inits the game makes before a load:
// the difficulty properties (DarkDifficultyInit) and the stand-in
// registration of the properties not reconstructed yet. Until the game
// loop (critical path 2), a stand-in base mode holds the database's loop
// clients (the object system, the file variables, the quest data) so
// that dbLoad's messages reach them.
static void RendererSwitchInit(void);

static void StandInCreateDatabase(void)
{
    static tLoopClientID *kBase[] = { &LOOPID_ObjSys, &LOOPID_FileVar, &LOOPID_Quest };
    static const sLoopClientDesc *kDescs[] = { &ObjSysLoopClientDesc, &FileVarClientDesc, &QuestDataLoopClientDesc,
                                               NULL };
    IAggregate *aggregate;
    ILoopManager *manager;
    ILoopClientFactory *factory;
    tLoopClientCookie cookie;
    sLoopModeDesc desc;
    DWORD start = GetTickCount();

    if (AppAggregateCreate(&IID_IAggregate) != S_OK) {
        ThiefLogAlways("boot: no application aggregate");
        return;
    }
    aggregate = AppGetObj(IAggregate);
    LoopManagerCreate(&IID_ILoopManager, NULL, aggregate, 16);
    PropertyManagerCreate();
    LinkManagerCreate();
    TraitManagerCreate();
    ObjectSystemCreate();
    DonorCacheCreate();
    QuestDataCreate();
    _CreateInputBinder(&IID_IInputBinder, &g_pInputBinder, aggregate);
    aggregate->Init();
    aggregate->Release();
    // The input binder's variables and bindings (darkinit's part of the
    // game's init: CommandInit, then InitIBVars with drk_bind's).
    g_pInputBinder->Init(NULL, NULL);
    CommandInit();
    SetGameIBVarsFunc(InitDarkIBVars);
    InitIBVars();
    RendererSwitchInit();
    DarkDifficultyInit();
    UnportedPropsInit();
    manager = AppGetObj(ILoopManager);
    factory = CreateLoopFactory(kDescs);
    manager->AddClientFactory(factory, &cookie);
    factory->Release();
    memset(&desc, 0, sizeof(desc));
    desc.name.pID = &LOOPMODE_StandInBase;
    strcpy(desc.name.szName, "Base");
    desc.ppClientIDs = kBase;
    desc.nClients = 3;
    manager->AddMode(&desc);
    manager->SetBaseMode(&LOOPMODE_StandInBase);
    manager->Release();
    DispatchInit();
    ThiefLogAlways("boot: database created in %lu ms (%d stand-in properties, %d relations)",
                   (unsigned long)(GetTickCount() - start), UnportedPropCount(), UnportedRelationCount());
}

// A .crf archive (found through the config's resname_base, ".\patches+.\res"
// in install.cfg) as a storage, NULL when it cannot be opened.
static cZipStorage *OpenArchive(const char *name)
{
    cFileStream *file = new cFileStream(NULL);
    cZipStorage *zip;
    DWORD start = GetTickCount();
    char path[256];

    if (!find_file_in_config_path(path, name, "resname_base")) {
        ThiefLogAlways("boot: %s not in resname_base", name);
        file->Release();
        return NULL;
    }

    file->SetName(path);
    if (!file->Open()) {
        ThiefLogAlways("boot: cannot open %s", path);
        file->Release();
        return NULL;
    }
    zip = new cZipStorage(NULL, file, path);
    file->Release();
    ThiefLogAlways("boot: %s directory read in %lu ms", path, (unsigned long)(GetTickCount() - start));
    return zip;
}

static IDirectDrawSurface *s_pPrimary;
// The game mode's picture (game_screen_size); the front end's is
// BOOT_WIDTH x BOOT_HEIGHT.
static int s_nGameWidth = BOOT_WIDTH, s_nGameHeight = BOOT_HEIGHT;

// The display in a width x height 16-bit mode with a new primary surface
// (the display device's SetMode).
static int SetScreenMode(IDirectDraw *directDraw, int width, int height)
{
    DDSURFACEDESC desc;

    if (s_pPrimary != NULL)
        s_pPrimary->Release();
    s_pPrimary = NULL;
    directDraw->SetDisplayMode(width, height, 16, 0, 0);
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    return directDraw->CreateSurface(&desc, &s_pPrimary, NULL) == DD_OK;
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
static int s_bGameMode;        // the game mode runs: clicks do not close

// Port: switching between the software and the hardware renderer while the
// game mode runs (the original takes game_hardware when the game mode
// starts). The command ppc_renderer [toggle|software|hardware], bound to
// Ctrl+Alt+R and run by the autotest's "renderer" command, asks for it;
// the game mode's loop switches between two frames.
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

// The command and its key in the game's context (after InitIBVars).
static void RendererSwitchInit(void)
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

// The autotest's "renderer [toggle|software|hardware]".
int UnportedRendererCommand(const char *arg)
{
    RendererCommand(arg);
    return TRUE;
}

static LRESULT CALLBACK BootWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE)
            PostMessageA(window, WM_CLOSE, 0, 0);
        return 0;
    case WM_LBUTTONDOWN:
        // A click closes the stand-in screens, not the game mode.
        if (!s_bGameMode)
            PostMessageA(window, WM_CLOSE, 0, 0);
        return 0;
    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wParam, lParam);
}

// panltool.cpp MoviePanel (0x004BE9F0) pushes a movie loop mode whose
// client (cMovieClient::ReceiveMessage) calls MoviePlaySynchronous; the
// loop modes are not reconstructed, so the movie plays at once. The SFX
// shutdown around it is left out (no SFX system yet).
static int MoviePanel(const char *name)
{
    char path[256];

    if (config_get_raw("no_movies", NULL, 0))
        return 0;
    if (!find_file_in_config_path(path, name, "movie_path")) {
        ThiefLogAlways("boot: %s not in movie_path", name);
        return 0;
    }
    MoviePlaySynchronous(path);
    return 1;
}

// drkmislp.cpp PushMovieOrBookMode (0x00591D10): "<name>.avi", or the
// book mode with "<name>_text_bg" when there is no movie (not
// reconstructed: logged).
static void PushMovieOrBookMode(const char *name)
{
    char movie[32];

    sprintf(movie, "%s.avi", name);
    if (!MoviePanel(movie))
        ThiefLogAlways("boot: no movie %s; the book mode is not reconstructed", movie);
}

// cMissionLoopClient::LoadFlags (0x00591990): the "flags" field of
// "miss_<n>" in the string resource missflag (strings.crf MISSFLAG.STR),
// parsed by the struct desc tools as flag names. The string resource
// and struct desc systems are not reconstructed: the line is read here.
static ulong LoadFlags(int mission)
{
    static const char *const names[] = { "skip", "no_briefing", "no_loadout", "cutscene", "end" };
    cZipStorage *zip = OpenArchive("strings.crf");
    IStoreStream *stream = zip ? zip->OpenStream("MISSFLAG.STR", 0) : NULL;
    char key[24], *text, *line, *value;
    ulong flags = 0;
    long size;
    unsigned i;

    if (stream == NULL) {
        ThiefLogAlways("boot: MISSFLAG.STR not in strings.crf");
        if (zip)
            zip->Release();
        return 0;
    }
    size = stream->GetSize();
    text = (char *)f_malloc((size_t)size + 1);
    stream->Read(size, text);
    text[size] = 0;
    stream->Close();
    stream->Release();
    zip->Release();
    sprintf(key, "miss_%d:", mission);
    for (line = strtok(text, "\r\n"); line != NULL; line = strtok(NULL, "\r\n")) {
        if (strncmp(line, key, strlen(key)) != 0 || (value = strchr(line, '"')) == NULL)
            continue;
        for (value = strtok(value + 1, "\", \t\""); value != NULL; value = strtok(NULL, "\", \t\""))
            for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
                if (strcmp(value, names[i]) == 0)
                    flags |= 1UL << i;
        break;
    }
    f_free(text);
    ThiefLogAlways("boot: miss_%d flags 0x%lx", mission, flags);
    return flags;
}

// The config variables the coming startup steps read, as the startup
// sees them after CoreEngineCreateObjects' config part.
static void LogConfig(void)
{
    static const char *const vars[] = {
        "game", "dark", "default_gamesys", "language", "resname_base", "load_path", "include_path",
        "movie_path", "script_module_path", "game_screen_size", "game_screen_depth",
        "game_hardware", "sfx_channels", "skip_starting_checks",
    };
    char value[80];
    unsigned i;

    for (i = 0; i < sizeof(vars) / sizeof(vars[0]); ++i) {
        if (config_get_raw(vars[i], value, sizeof(value)))
            ThiefLogAlways("boot: config %s = \"%s\"", vars[i], value);
        else
            ThiefLogAlways("boot: config %s undefined", vars[i]);
    }
}

static void PlayIntro(void)
{
    PushMovieOrBookMode("intro");
}

// The game mode until the loop modes exist: the software portal renderer
// (portal.cpp) draws the world from the player's eye. The player walks
// with the physics (phcore.cpp); the keys and the mouse go through the
// input binder (gen_bind.cpp, the bindings of default.bnd, dark.bnd and
// user.bnd, context 1) as in the game: the mouse turns and looks
// (headmove.c; the pointer is hidden and kept in the middle of the
// screen). With the test hooks' fly command (or ppc_fly) the camera flies freely
// instead, through walls: the same keys, Space/C or R/F rise and fall,
// Shift is faster. Escape quits; the test hooks' script commands (goto,
// where, bench, fly) run while messages are pumped. A frame is drawn
// every time round, like the game's loop; after each goto and every 64
// frames its numbers are logged.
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

static void StandInGameMode(IDirectDraw *directDraw)
{
    MSG message;
    DDSURFACEDESC desc;
    IDirectDrawSurface *offscreen = NULL;
    sPortDebugCamera camera;
    sPortalStats stats;
    ulong serial = (ulong)-1, newSerial, frames = 0, frameTime = 0, benchTime = 0;
    DWORD last = GetTickCount(), now, start;
    ulong simFrameMs = 0;
    int first = TRUE, bench, benchTotal, benchCells = 0, benchPolys = 0, benchSurfaces = 0;
    int hardware = FALSE, capture;
    char hardwareValue[16];

    GameScreenSize(&s_nGameWidth, &s_nGameHeight);
    if ((s_nGameWidth != BOOT_WIDTH || s_nGameHeight != BOOT_HEIGHT) &&
        !SetScreenMode(directDraw, s_nGameWidth, s_nGameHeight)) {
        s_nGameWidth = BOOT_WIDTH;
        s_nGameHeight = BOOT_HEIGHT;
        SetScreenMode(directDraw, s_nGameWidth, s_nGameHeight);
    }
    ThiefLogAlways("boot: game screen %dx%d", s_nGameWidth, s_nGameHeight);
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    desc.dwWidth = s_nGameWidth;
    desc.dwHeight = s_nGameHeight;
    if (s_pPrimary == NULL || PortDebugCamera() == NULL ||
        directDraw->CreateSurface(&desc, &offscreen, NULL) != DD_OK ||
        !portal_render_init(s_nGameWidth, s_nGameHeight, ThiefDDrawIsRGB555())) {
        ThiefLogAlways("boot: no renderer (palette, camera or surface missing)");
        offscreen = NULL;
    }
    // ScrnModeGetConfig (scrnmode.cpp): game_hardware chooses lgd3d. Port:
    // only when it is set and not 0, until the RAVE renderer is accepted
    // (the original's default is hardware); without a usable engine the
    // software renderer stays, as on a PC without Direct3D.
    if (offscreen != NULL && config_get_raw("game_hardware", hardwareValue, sizeof(hardwareValue)) &&
        atoi(hardwareValue) != 0)
        hardware = portal_lgd3d_init(s_nGameWidth, s_nGameHeight, !config_get_raw("ppc_no_zbuffer", NULL, 0));
    ThiefLogAlways("boot: game mode stand-in: %s renderer, %s (W/A/S/D and arrows move, mouse looks, "
                   "Shift creeps), Escape quits", hardware ? "hardware (lgd3d on RAVE)" : "software",
                   PortDebugFly() ? "free camera" : "player");
    s_bGameMode = TRUE;
    ShowCursor(FALSE);
    SetCursorPos(s_nGameWidth / 2, s_nGameHeight / 2);
    // The game mode's input (dark_init_game_mode): the binder's handler in
    // context 1 for raw keys, mouse buttons and moves, joystick; the
    // mouse polled every frame.
    UnportedInputSetScreen((short)s_nGameWidth, (short)s_nGameHeight);
    headmoveInit();
    uiSetMouseMotionPolling(TRUE);
    InstallIBHandler(1, UI_EVENT_KBD_RAW | UI_EVENT_MOUSE | UI_EVENT_MOUSE_MOVE | UI_EVENT_JOY, TRUE);
    s_nRendererRequest = kRendererKeep;
    for (;;) {
        // ppc_renderer: the other renderer from the next frame on; without
        // a usable RAVE engine the software one stays.
        if (s_nRendererRequest != kRendererKeep && offscreen != NULL) {
            int want = s_nRendererRequest == kRendererToggle ? !hardware : s_nRendererRequest == kRendererHardware;

            s_nRendererRequest = kRendererKeep;
            if (want && !hardware) {
                hardware = portal_lgd3d_init(s_nGameWidth, s_nGameHeight, !config_get_raw("ppc_no_zbuffer", NULL, 0));
                ThiefLogAlways("renderer: %s", hardware ? "hardware (lgd3d on RAVE)" : "no RAVE engine, software stays");
            } else if (!want && hardware) {
                portal_lgd3d_term();
                ThiefDDrawInvalidate();
                hardware = FALSE;
                ThiefLogAlways("renderer: software");
            }
        }
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                if (hardware) {
                    portal_lgd3d_term();
                    ThiefDDrawInvalidate();
                }
                if (offscreen)
                    offscreen->Release();
                if (s_nGameWidth != BOOT_WIDTH || s_nGameHeight != BOOT_HEIGHT) {
                    s_nGameWidth = BOOT_WIDTH;
                    s_nGameHeight = BOOT_HEIGHT;
                    SetScreenMode(directDraw, BOOT_WIDTH, BOOT_HEIGHT);
                }
                RemoveIBHandler();
                uiSetMouseMotionPolling(FALSE);
                ShowCursor(TRUE);
                s_bGameMode = FALSE;
                return;
            }
            UnportedInputMessage(&message);
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (offscreen == NULL) {
            Sleep(10);
            continue;
        }
        now = GetTickCount();
        newSerial = PortDebugCameraSerial();
        camera = *PortDebugCamera();
        {
            ulong simMs = SimTimeAdvance(now - last);

            simFrameMs = simMs;
            float dt = simMs * 0.001f;

            // A goto or the start puts the player there: its eye at the
            // camera.
            if (newSerial != serial && !PortDebugFly()) {
                mxs_vector at = camera.pos;

                // 0.05 higher: a foot exactly on the floor's plane would
                // not hit it and sink until the knee does.
                at.z -= PLAYER_HEAD_POS + PlayerGetEyeOffset().z - 0.05f;
                PhysCreateDefaultPlayer(at, camera.heading);
                g_pPlayerModel->headPitch = camera.pitch;
                headmoveKeyboardReset();
                PhysZeroRotationalVelocity();
                PlayerModeReset();
                PlayerMotionReset();
                PlayerMovementReset();
                UpdatePlayerSpeed();
            }
            if (PortDebugFly() || g_pPlayerModel == NULL)
                MoveCamera(&camera, dt);
            else {
                // dark_sim_update_frame: the mouse's move event, the
                // head (headmoveCheck); physloop.cpp's frame: the motions,
                // then the physics; the player loop's footsteps after them.
                UnportedInputFrame(simMs);
                headmoveCheck((int)simMs);
                PlayerMotionUpdate((float)simMs);
                PhysUpdate((long)simMs);
                PlayerMovementUpdate();
                PhysGetPlayerEye(&camera.pos, &camera.heading, &camera.pitch, &camera.bank);
            }
            // bench N: a whole turn in N frames.
            if ((bench = PortDebugBenchFrames(&benchTotal)) > 0) {
                camera.heading += 360.0f / benchTotal;
                if (!PortDebugFly() && g_pPlayerModel != NULL)
                    g_pPlayerModel->heading = camera.heading;
                if (bench == benchTotal)
                    benchTime = benchCells = benchPolys = benchSurfaces = 0;
            }
            if (memcmp(&camera, PortDebugCamera(), sizeof(camera)) != 0)
                PortDebugMoveCamera(&camera);
        }
        last = now;
        if (PortDebugFrameMs() > 0)
            Sleep(PortDebugFrameMs());
        // The hardware renderer shows the frame itself; the picture comes
        // back into the surface only for a screenshot.
        capture = !hardware || ThiefShellWantsPicture();
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        if (capture && offscreen->Lock(NULL, &desc, 0, NULL) != DD_OK)
            continue;
        start = GetTickCount();
        // update_terrain_animation (portal.c): the media, then the lights.
        MedMoUpdateCellMotion((long)simFrameMs);
        ObjAnimLightFrameUpdate((long)simFrameMs);
        rendobj_update(GetSimTime());
        portal_render_scene((const sPortalCamera *)&camera, capture ? (ushort *)desc.lpSurface : NULL,
                            (int)desc.lPitch, &stats);
        if (capture) {
            offscreen->Unlock(NULL);
            s_pPrimary->BltFast(0, 0, offscreen, NULL, DDBLTFAST_WAIT);
        } else {
            ThiefShellHardwareFrame();
        }
        frameTime += GetTickCount() - start;
        ++frames;
        if (bench > 0) {
            benchTime += GetTickCount() - start;
            benchCells += stats.cells;
            benchPolys += stats.polys;
            benchSurfaces += stats.surfaces;
            PortDebugBenchFrame();
            if (bench == 1)
                ThiefLogAlways("bench: %d frames, average %lu ms (%.1f fps), %d cells, %d polygons, %d surfaces built per "
                               "frame", benchTotal, benchTime / benchTotal,
                               benchTime ? benchTotal * 1000.0 / benchTime : 0.0, benchCells / benchTotal,
                               benchPolys / benchTotal, benchSurfaces / benchTotal);
        }
        if (first || serial != newSerial || (frames & 63) == 0)
            ThiefLogAlways("render: frame %lu in %lu ms (avg %lu): cell %d, %d cells, %d polygons, %d objects, %d surfaces built, "
                           "camera %.2f %.2f %.2f %.1f %.1f", frames, (unsigned long)(GetTickCount() - start),
                           frameTime / frames, stats.cell, stats.cells, stats.polys, stats.objects, stats.surfaces, camera.pos.x,
                           camera.pos.y, camera.pos.z, camera.heading, camera.pitch);
        first = FALSE;
        serial = newSerial;
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR commandLine, int)
{
    static char empty[1];
    const char *argv[32];
    int argc = 1;
    WNDCLASSA windowClass;
    HWND window;
    IDirectDraw *directDraw = NULL;
    IDirectSound *directSound = NULL;
    DWORD start;
    ulong flags;
    cZipStorage *zip;
    int mission = 0, difficulty = 0;

    ThiefLogAlways("boot: Thief PPC m2 (stand-in WinMain)");
    // entrywin.cpp WinMain (0x00652A60): up to 30 space-separated
    // arguments after an empty program name, then _AppMain, which reaches
    // CoreEngineCreateObjects through AppCreateObjects.
    argv[0] = empty;
    for (argv[1] = strtok(commandLine, " "); argv[argc] != NULL && argc <= 30;)
        argv[++argc] = strtok(NULL, " ");
    start = GetTickCount();
    CoreEngineCreateObjects(argc, argv);
    ThiefLogAlways("boot: config read in %lu ms", (unsigned long)(GetTickCount() - start));
    LogConfig();
    StandInCreateDatabase();
    PortDebugInit();
    mission = PortDebugMission();
    memset(&windowClass, 0, sizeof(windowClass));
    windowClass.lpfnWndProc = BootWindowProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = "Thief";
    RegisterClassA(&windowClass);
    window = CreateWindowExA(0, "Thief", "Thief", WS_POPUP, 0, 0, BOOT_WIDTH, BOOT_HEIGHT, NULL, NULL, instance, NULL);
    if (DirectDrawCreate(NULL, &directDraw, NULL) != DD_OK)
        return 1;
    directDraw->SetCooperativeLevel(window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
    // The front end's panels draw 16-bit (UnportedMenu.cpp); the game
    // mode's 8-bit software renderer comes with Phase 3.
    directDraw->SetDisplayMode(BOOT_WIDTH, BOOT_HEIGHT, 16, 0, 0);
    {
        DDSURFACEDESC desc;

        // The game's screen (the display device's primary) exists before
        // the mission loop's first state plays the intro into it.
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DDSD_CAPS;
        desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
        if (directDraw->CreateSurface(&desc, &s_pPrimary, NULL) != DD_OK)
            ThiefLogAlways("boot: no primary surface");
    }
    if (DirectSoundCreate(NULL, &directSound, NULL) == DS_OK)
        directSound->SetCooperativeLevel(window, DSSCL_PRIORITY);

    // cMissionLoopClient::OnFrame (drkmislp.cpp 0x00591440) state 1: the
    // intro unless skip_intro, which it then sets unless always_play_intro
    // (cam.cfg keeps it, so the intro plays once).
    if (mission == 0 && !config_get_raw("skip_intro", NULL, 0)) {
        PushMovieOrBookMode("intro");
        if (!config_get_raw("always_play_intro", NULL, 0))
            config_set_string("skip_intro", "");
    }
    // State 2: the main menu and the New Game screen (stand-in); Start
    // Training resets the mission loop to mission 1, Skip Training to 2
    // (states 3 and 4: sim reset, no select_missions).
    if (mission == 0 && s_pPrimary != NULL && (zip = OpenArchive("intrface.crf")) != NULL) {
        mission = StandInMenus(directDraw, s_pPrimary, zip, PlayIntro, &difficulty);
        zip->Release();
    }
    if (mission > 0) {
        char name[16];

        // State 5: the mission's flags (miss_1: no_loadout); state 6: the
        // briefing B<nn> unless no_briefing.
        flags = LoadFlags(mission);
        sprintf(name, "B%02d", mission);
        if (!(flags & 2) && PortDebugMission() == 0)
            PushMovieOrBookMode(name);
        // State 7: the loading mode, then the mission. The difficulty
        // reaches the quest data with the database load (Phase 3).
        ThiefLogAlways("boot: difficulty %d, loading miss%d.mis", difficulty, mission);
        // The game palette (pal.crf) and the texture families (fam.crf).
        if ((zip = OpenArchive("pal.crf")) != NULL) {
            TexmemLoadPalette(zip);
            zip->Release();
        }
        zip = OpenArchive("fam.crf");
        {
            // The object models and their textures (obj.crf), the AI and
            // creature meshes (mesh.crf), the motions' capture data
            // (motions.crf).
            cZipStorage *obj = OpenArchive("obj.crf");
            cZipStorage *mesh = OpenArchive("mesh.crf");
            cZipStorage *motions = OpenArchive("motions.crf");

            if (StandInLoadMission(mission, difficulty, zip, obj, mesh, motions))
                StandInGameMode(directDraw);
            if (motions)
                motions->Release();
            if (mesh)
                mesh->Release();
            if (obj)
                obj->Release();
        }
        if (zip)
            zip->Release();
    }
    ThiefLogAlways("boot: done");
    if (directSound != NULL)
        directSound->Release();
    if (s_pPrimary != NULL)
        s_pPrimary->Release();
    directDraw->Release();
    return 0;
}
