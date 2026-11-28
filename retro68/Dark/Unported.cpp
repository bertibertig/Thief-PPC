// Thief PPC: stand-ins for what is not reconstructed yet in the
// application's startup (initedit.cpp): CoreEngineCreateObjects'
// aggregate part (init.cpp 0x0041C5A0: the script manager, the loop
// manager, the database's managers, the sim manager, the input binder,
// the game shell with the display) and the startup's config log. The front end's panels are
// stand-ins in UnportedPanels.cpp, the mission's load in
// UnportedMission.cpp, the game mode's screen, camera and scene in
// UnportedGame.cpp.

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ddraw.h"
#include "dsound.h"
#include "win32.h"

#include "campaign.h"
#include "gamestr.h"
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
#include "scrptapi.h"
#include "traitman.h"
#include "trcache.h"

HRESULT PropertyManagerCreate();

#define BOOT_WIDTH 640
#define BOOT_HEIGHT 480

// mprintf, the print function 1.37 gives the script manager.
static int ScriptPrint(const char *format, ...)
{
    char text[256];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    ThiefLog("script: %s", text);
    return 0;
}

// CoreEngineCreateObjects' aggregate part (Dromed.exe 0x0041C5A0, in its
// order: the script manager (after the game shell there, with the sim
// time as the messages' time), the loop manager and LoopApp, the database's managers: property,
// link and trait manager, object system, donor cache, then the quest data
// the sim manager and the campaign), the input binder and the game shell's stand-in.
// _AppMain inits the aggregate after AppCreateObjects (LoopApp adds the
// clients and modes, Dark its own).
void StandInCreateObjects(void)
{
    IAggregate *aggregate = AppGetObj(IAggregate);
    DWORD start = GetTickCount();

    _ScriptManCreate(&IID_IScriptMan, NULL, aggregate, GetSimTime, ScriptPrint);
    LoopManagerCreate(&IID_ILoopManager, NULL, aggregate, 16);
    LoopAppCreate();
    PropertyManagerCreate();
    LinkManagerCreate();
    TraitManagerCreate();
    ObjectSystemCreate();
    DonorCacheCreate();
    QuestDataCreate();
    SimManagerCreate();
    GameStringsCreate();
    CampaignCreate();
    _CreateInputBinder(&IID_IInputBinder, &g_pInputBinder, aggregate);
    UnportedGameShellCreate();
    aggregate->Release();
    ThiefLogAlways("boot: objects created in %lu ms", (unsigned long)(GetTickCount() - start));
}

// The config variables the coming startup steps read, as the startup
// sees them after CoreEngineCreateObjects' config part.
void StandInLogConfig(void)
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
