// Thief PPC: src\initedit.cpp (Dromed.exe module initedit.obj), the
// application's objects, init and exit, without DromEd's editor (its
// systems, tools, dialogs and edit mode): the game starts in the mission
// loop's mode (dark_init_game).
//
// Port: CoreEngineCreateObjects' aggregate part is a stand-in
// (StandInCreateObjects, Unported.cpp); after CoreEngineAppInit the port
// registers its own commands and the stand-in properties, reads the test
// hooks and with ppc_mission starts that mission's new game.

#include "appcore.h"

#include "dbfile.h"
#include "drkmislp.h"
#include "gameapp.h"
#include "init.h"
#include "objmodel.h"
#include "PortDebug.h"
#include "sdestool.h"
#include "thief_platform.h"
#include "UnportedGame.h"
#include "UnportedPanels.h"
#include "UnportedProps.h"

void StandInCreateObjects(void);
void StandInLogConfig(void);

// Dromed.exe 0x00543060 (DromEd's editor systems, edit tools and object
// editors left out; the structure description tools stay, the scripts
// use them)
long AppCreateObjects(int argc, const char *argv[])
{
    DWORD start = GetTickCount();

    CoreEngineCreateObjects(argc, argv);
    ThiefLogAlways("boot: config read in %lu ms", (unsigned long)(GetTickCount() - start));
    StandInLogConfig();
    StandInCreateObjects();
    GameSysCreate();
    SdescToolsCreate();
    return 0;
}

// Dromed.exe 0x00543120: the core's init. The game's primordial mode is
// the mission loop's (dark_init_game); DromEd's edit or game mode
// otherwise, its dialogs and its new world are left out.
long AppInit(void)
{
    int mission;

    CoreEngineAppInit();
    UnportedGameCommandsInit();
    UnportedPropsInit();
    PortDebugInit();
    if ((mission = PortDebugMission()) != 0)
        UnportedNewGame(mission, 0, FALSE);
    return 0;
}

// Dromed.exe 0x00543260: DromEd's save_on_exit (dbSave) left out.
long AppExit(void)
{
    dbReset();
    ObjModelFreeAll(); // objmodelFreeAllModels
    CoreEngineAppExit();
    return 0;
}
