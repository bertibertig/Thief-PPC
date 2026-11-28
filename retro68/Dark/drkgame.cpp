// Thief PPC: src\dark\drkgame.cpp (Dromed.exe module drkgame.obj), in
// part: Dark's init (dark_init_game: every Dark system's init, the game's
// input variables) and its sim frame (the head's movement from the
// mouse).
//
// Not reconstructed yet: in dark_init_game the overlay and fixup_player
// commands, the screen mode constraint, the colors, the metagame, Dark's
// reactions, links and properties, inventory,
// creatures, the player's arm (PlayerCbllm: its init and, in the player
// create hook, its creation and destruction; the config's player_model), lock picking, bow, body carrying, power-ups, the inventory
// ui, sound, breath, combat, loot, debriefing, mission data, automap,
// loadout, messages, AI, books, voice-overs, menus, saves, reports and
// statistics, and the sim listener for the statistics; in the sim frame
// the animated textures, playerHeadControl, the head focus, the pick
// frame, breathing and the player's arm; dark_rend_update_frame's
// greek letters and messages; dark_start_gamemode's and
// dark_end_gamemode's region handler, terminals, pick focus and
// inventory ui; dark_term_game's other systems.

#include "drkgame.h"

#include "appagg.h"
#include "drkdiff.h"
#include "drkmislp.h"
#include "gen_bind.h"
#include "headmove.h"
#include "init.h"
#include "linkman.h"
#include "physapi.h"
#include "plyrloop.h"
#include "relation.h"
#include "simtime.h"

// Dromed.exe 0x0058DE80: the player's model name from player_model, its
// arm, and its physics.
static void DarkPlayerCreateHook(int msg, ObjID player)
{
    if (msg == kPlayerCreate) {
        // player_model: ObjSetModelName; PlayerCbllmCreate()
        PhysCreateDefaultPlayerObj(player);
    }
    // kPlayerDestroy: PlayerCbllmDestroy(); kPlayerLoad: PlayerCbllmCreate()
}

// Dromed.exe 0x0058DEF0: the source of the one PlayerFactory link.
static ObjID DarkPlayerFactory(void)
{
    ILinkManager *linkMan = AppGetObj(ILinkManager);
    IRelation *factory = linkMan->GetRelationNamed("PlayerFactory");
    LinkID link = factory != NULL ? factory->GetSingleLink(LINKOBJ_WILDCARD, LINKOBJ_WILDCARD) : LINKID_NULL;
    sLink data;
    ObjID obj = OBJ_NULL;

    if (link != LINKID_NULL && factory->Get(link, &data))
        obj = data.source;
    SafeRelease(factory);
    SafeRelease(linkMan);
    return obj;
}

// Dromed.exe 0x0058DE60
static void DarkPlayerInit(void)
{
    // PlayerCbllmInit()
    HookPlayerCreate(DarkPlayerCreateHook);
    HookPlayerFactory(DarkPlayerFactory);
}

// Dromed.exe 0x0058DC20
void dark_init_game(void)
{
    MissionLoopInit();
    // DromEd starts in the mission loop with start_metagame or play; the
    // game always does.
    gPrimordialMode = DescribeMissionLoopMode();
    DarkPlayerInit();
    DarkDifficultyInit();
    SetGameIBVarsFunc(InitDarkIBVars);
}

// Dromed.exe 0x0058DFB0
void dark_term_game(void)
{
    MissionLoopTerm();
}

// Dromed.exe 0x0058D860
void dark_start_gamemode(int resume)
{
    (void)resume;
}

// Dromed.exe 0x0058DA10
void dark_end_gamemode(int suspend)
{
    (void)suspend;
}

// Dromed.exe 0x0058D7C0
void dark_sim_update_frame(void)
{
    headmoveCheck((int)GetSimFrameTime());
}

// Dromed.exe 0x0058D810
void dark_rend_update_frame(void)
{
}
