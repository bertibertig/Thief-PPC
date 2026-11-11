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
#include "litprop.h"
#include "medmotn.h"
#include "simtime.h"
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
    aggregate->Init();
    aggregate->Release();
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
static int s_bGameMode;        // the game mode runs: clicks do not close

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
// with the physics (phcore.cpp) on Thief's default keys (user.bnd): W/Up
// and S/Down forward and back, A/D (Z) sideways, Shift creeps; Left/Right
// turn, PageUp/PageDown look up and down, End levels the view, the mouse
// turns and looks (the pointer is hidden and kept in the middle of the
// screen). The keyboard turning of the original (headmove.c, with its
// acceleration) is not reconstructed: a fixed 90 degrees a second here.
// With the test hooks' fly command (or ppc_fly) the camera flies freely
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

// Turning and looking (dt in seconds).
static void LookInput(float *heading, float *pitch, float dt)
{
    POINT pointer;

    if (PortDebugFly() || g_pPlayerModel == NULL) {
        if (KeyDown(VK_LEFT))
            *heading += 90.0f * dt;
        if (KeyDown(VK_RIGHT))
            *heading -= 90.0f * dt;
    } else
        *heading += headmoveComputeKeyboardTurn((int)(dt * 1000.0f + 0.5f)) * (360.0f / 65536.0f);
    if (KeyDown(VK_PRIOR))
        *pitch -= 60.0f * dt;
    if (KeyDown(VK_NEXT))
        *pitch += 60.0f * dt;
    if (KeyDown(VK_END))
        *pitch = 0;
    // Mouse look: the pointer's way from the middle, then back there.
    if (GetCursorPos(&pointer) && (pointer.x != BOOT_WIDTH / 2 || pointer.y != BOOT_HEIGHT / 2)) {
        *heading -= (pointer.x - BOOT_WIDTH / 2) * MOUSE_DEGREES_PER_PIXEL;
        *pitch += (pointer.y - BOOT_HEIGHT / 2) * MOUSE_DEGREES_PER_PIXEL;
        SetCursorPos(BOOT_WIDTH / 2, BOOT_HEIGHT / 2);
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

// The movement keys as the bindings' commands set them (+walkfast is
// "forward 2", +backfast "forward -2", +moveleftfast/+moverightfast
// "sidestep -2/2", +creepon), then the player's speed (plyrmode.cpp).
static void PlayerInput(float dt)
{
    static float s_forward, s_sidestep, s_turning;
    static int s_creep;
    float forward = 0, sidestep = 0, turning = 0;
    int creep = KeyDown(VK_SHIFT);

    if (KeyDown(VK_UP) || KeyDown('W'))
        forward += 2;
    if (KeyDown(VK_DOWN) || KeyDown('S'))
        forward -= 2;
    if (KeyDown('A') || KeyDown('Z'))
        sidestep -= 2;
    if (KeyDown('D'))
        sidestep += 2;
    if (KeyDown(VK_LEFT))
        turning -= 2;
    if (KeyDown(VK_RIGHT))
        turning += 2;
    // user.bnd: space +jump, c/f crouch, q/e/x +leanleft/+leanright/
    // +leanforward; the commands go out when a key changes.
    {
        static const int kKeys[] = { VK_SPACE, 'C', 'F', 'Q', 'E', 'X' };
        static void (*const kBinds[])(float) = { BindJump, BindCrouch, BindCrouch, BindLeanLeft, BindLeanRight,
                                                  BindLeanForward };
        static int s_down[6];
        int i, down;

        for (i = 0; i < 6; ++i) {
            down = KeyDown(kKeys[i]);
            if (down == s_down[i])
                continue;
            s_down[i] = down;
            // crouch is not a "+" command: it runs when the key goes down.
            if (down || kBinds[i] != BindCrouch)
                kBinds[i](down ? 1.0f : 0.0f);
        }
    }
    if (forward != s_forward || sidestep != s_sidestep || turning != s_turning || creep != s_creep) {
        s_forward = forward;
        s_sidestep = sidestep;
        s_turning = turning;
        s_creep = creep;
        SetForwardState(forward);
        SetSidestepState(sidestep);
        SetTurningState(turning);
        SetCreepState(creep);
        UpdatePlayerSpeed();
    }
    LookInput(&g_pPlayerModel->heading, &g_pPlayerModel->headPitch, dt);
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

    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    desc.dwWidth = BOOT_WIDTH;
    desc.dwHeight = BOOT_HEIGHT;
    if (s_pPrimary == NULL || PortDebugCamera() == NULL ||
        directDraw->CreateSurface(&desc, &offscreen, NULL) != DD_OK ||
        !portal_render_init(BOOT_WIDTH, BOOT_HEIGHT, ThiefDDrawIsRGB555())) {
        ThiefLogAlways("boot: no renderer (palette, camera or surface missing)");
        offscreen = NULL;
    }
    ThiefLogAlways("boot: game mode stand-in: software renderer, %s (W/A/S/D and arrows move, mouse looks, "
                   "Shift creeps), Escape quits", PortDebugFly() ? "free camera" : "player");
    s_bGameMode = TRUE;
    ShowCursor(FALSE);
    SetCursorPos(BOOT_WIDTH / 2, BOOT_HEIGHT / 2);
    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                if (offscreen)
                    offscreen->Release();
                ShowCursor(TRUE);
                s_bGameMode = FALSE;
                return;
            }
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
                PlayerModeReset();
                PlayerMotionReset();
                PlayerMovementReset();
                UpdatePlayerSpeed();
            }
            if (PortDebugFly() || g_pPlayerModel == NULL)
                MoveCamera(&camera, dt);
            else {
                // physloop.cpp's frame: the motions, then the physics;
                // the player loop's footsteps after them.
                PlayerInput(dt);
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
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        if (offscreen->Lock(NULL, &desc, 0, NULL) != DD_OK)
            continue;
        start = GetTickCount();
        // update_terrain_animation (portal.c): the media, then the lights.
        MedMoUpdateCellMotion((long)simFrameMs);
        ObjAnimLightFrameUpdate((long)simFrameMs);
        rendobj_update(GetSimTime());
        portal_render_scene((const sPortalCamera *)&camera, (ushort *)desc.lpSurface, (int)desc.lPitch, &stats);
        offscreen->Unlock(NULL);
        s_pPrimary->BltFast(0, 0, offscreen, NULL, DDBLTFAST_WAIT);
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
