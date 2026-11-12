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
// platform movie player), then the mission (UnportedMission.cpp: the
// database, world rep, textures and player start through the
// reconstructed loaders), and runs the game mode through the loop
// (ILoop::Go; the clients in gamemode.cpp and basemode.cpp, the screen,
// camera and scene stand-ins in UnportedGame.cpp). ppc_mission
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
#include "UnportedGame.h"
#include "drkloop.h"
#include "loopids.h"
#include "simman.h"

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

// CoreEngineCreateObjects' aggregate part (Dromed.exe 0x0041C5A0, in its
// order: the loop manager and LoopApp, the database's managers: property,
// link and trait manager, object system, donor cache, then the quest data
// and the sim manager), the game shell's stand-in, the aggregate's init
// (LoopApp adds the clients and modes, Dark its own), then
// CoreEngineAppInit (kMsgAppInit to every client, the input binder's
// variables). The properties not reconstructed yet are registered by
// their stand-in after that.
static void StandInCreateObjects(void)
{
    IAggregate *aggregate = AppGetObj(IAggregate);
    DWORD start = GetTickCount();

    LoopManagerCreate(&IID_ILoopManager, NULL, aggregate, 16);
    LoopAppCreate();
    PropertyManagerCreate();
    LinkManagerCreate();
    TraitManagerCreate();
    ObjectSystemCreate();
    DonorCacheCreate();
    QuestDataCreate();
    SimManagerCreate();
    _CreateInputBinder(&IID_IInputBinder, &g_pInputBinder, aggregate);
    UnportedGameShellCreate();
    aggregate->Init();
    aggregate->Release();
    CommandInit();
    CoreEngineAppInit();
    UnportedGameCommandsInit();
    UnportedPropsInit();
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

static LRESULT CALLBACK BootWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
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

// cMissionLoopClient::OnFrame (drkmislp.cpp 0x00591440) after the
// mission's preparation: the sim starts (ISimManager::StartSim), the game
// mode runs (the original pushes it on the mission loop mode; the port
// runs it with ILoop::Go until Escape ends the loop's modes), then the
// sim stops.
static void StandInRunGameMode(IDirectDraw *directDraw)
{
    ISimManager *simMan = AppGetObj(ISimManager);
    ILoop *loop = AppGetObj(ILoop);

    UnportedGameSetDisplay(directDraw, &s_pPrimary);
    simMan->StartSim();
    loop->Go(DescribeGameMode(0));
    simMan->StopSim();
    SafeRelease(loop);
    SafeRelease(simMan);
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
    // _AppMain (appcore.cpp 0x005DB5E0): the application aggregate first.
    if (AppAggregateCreate(&IID_IAggregate) != S_OK) {
        ThiefLogAlways("boot: no application aggregate");
        return 1;
    }
    start = GetTickCount();
    CoreEngineCreateObjects(argc, argv);
    ThiefLogAlways("boot: config read in %lu ms", (unsigned long)(GetTickCount() - start));
    LogConfig();
    StandInCreateObjects();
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
                StandInRunGameMode(directDraw);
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
