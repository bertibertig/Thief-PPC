// Thief PPC: src\dark\drkmislp.cpp (Dromed.exe module drkmislp.obj), the
// mission loop. Its mode is the game's primordial mode (dark_init_game);
// its client takes one step per frame through the states below, and each
// step that pushes a mode (a movie, the main menu, the loading screen,
// the game mode, ...) resumes it when that mode ends or unwinds back to
// it. The state is a campaign file variable (MISSLOOP); after a load the
// current state runs again.
//
// Port: the string resource (missflag) and its struct description parse
// are stand-ins (UnportedPanels.cpp); the checkpoint (DarkSaveCheckpoint,
// DarkRestoreCheckpoint) and the loot preparation (DarkLootPrepMission)
// are not reconstructed yet; the panels the states push are stand-ins
// (UnportedPanels.cpp).

#include "drkmislp.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "appagg.h"
#include "cfgtool.h"
#include "command.h"
#include "config.h"
#include "dbfile.h"
#include "drkdiff.h"
#include "drkloop.h"
#include "filevar.h"
#include "loopapi.h"
#include "plyrloop.h"
#include "questapi.h"
#include "simman.h"
#include "simstate.h"
#include "simtime.h"
#include "thief_platform.h"
#include "UnportedPanels.h"

DEFINE_LG_GUID(LOOPID_Mission, 0x342);
DEFINE_LG_GUID(LOOPMODE_Mission, 0x343);

static const char kFile[] = "r:\\prj\\campatch\\skup\\campatch\\src\\dark\\drkmislp.cpp";

enum eMissLoopState {
    kMissLoopStart,        // 0
    kMissLoopIntro,        // 1: the intro movie, once
    kMissLoopMenu,         // 2: the main menu
    kMissLoopSimReset,     // 3: the sim stops, the database goes
    kMissLoopMetaGame,     // 4: select_missions
    kMissLoopFlags,        // 5: the mission's flags, skipped missions
    kMissLoopBriefing,     // 6
    kMissLoopLoading,      // 7: the loading screen loads the mission
    kMissLoopPrep,         // 8: difficulty, player, loot
    kMissLoopLoadout,      // 9
    kMissLoopGame,         // 10: the sim starts, the game mode runs
    kMissLoopSimStop,      // 11
    kMissLoopEndMovie,     // 12: success or death
    kMissLoopDebrief,      // 13
    kMissLoopCutscene,     // 14
    kMissLoopNextMission,  // 15
    kMissLoopMissionDone,  // 16
    kMissLoopRestart,      // 17: back to the sim reset
    kMissLoopRestore,      // 18: the checkpoint, then the sim reset
    kMissLoopCheckComplete // 19: a failed mission restores
};

// Dromed.exe 0x0077F5B8: the states in their order; a state's next one
// follows it in the list.
static const int s_StateOrder[] = {
    kMissLoopStart, kMissLoopIntro, kMissLoopMenu, kMissLoopSimReset, kMissLoopMetaGame,
    kMissLoopFlags, kMissLoopBriefing, kMissLoopLoading, kMissLoopPrep, kMissLoopLoadout,
    kMissLoopGame, kMissLoopSimStop, kMissLoopEndMovie, kMissLoopDebrief, kMissLoopCheckComplete,
    kMissLoopCutscene, kMissLoopNextMission, kMissLoopMissionDone, kMissLoopRestart,
};

// The mission's flags (MISSFLAG.STR).
enum eMissionFlags {
    kMissionSkip = 0x1,
    kMissionNoBriefing = 0x2,
    kMissionNoLoadout = 0x4,
    kMissionCutscene = 0x8,
    kMissionEnd = 0x10
};

struct sMissLoopState {
    int mission;     // 0x009CF6E8
    ulong flags;     // 0x009CF6EC
    int state;       // 0x009CF6F0: the state this frame runs
    int next;        // 0x009CF6F4
    int nextMission; // 0x009CF6F8: miss_<n>_next, 0 for n + 1
};

// Dromed.exe 0x0077F620
extern const sFileVarDesc kMissLoopVarDesc;
const sFileVarDesc kMissLoopVarDesc = {
    kCampaignVar, { "MISSLOOP" }, "Mission Loop State", "sMissLoopState", { 1, 0 }, { 1, 0 }, "dark", "5l"
};

class cMissLoopState : public cFileVar<sMissLoopState, &kMissLoopVarDesc> {
public:
    // Dromed.exe 0x005913E0: mission 1, from the start (0x0077F608).
    virtual void Reset()
    {
        mission = 1;
        flags = 0;
        state = kMissLoopStart;
        next = kMissLoopStart;
        nextMission = 0;
    }
    // Dromed.exe 0x00591410: a loaded state runs again.
    virtual void Update() { next = state; }
};

static cMissLoopState gMissLoop;
static SimState gMissionSimState;          // 0x009CF6FC: nothing runs
static tLoopClientCookie gMissionFactory = (tLoopClientCookie)-1; // 0x0077F5B0

// Dromed.exe 0x005918F0
static int NextState(int state)
{
    unsigned i;

    for (i = 0; i + 1 < sizeof(s_StateOrder) / sizeof(s_StateOrder[0]); ++i)
        if (s_StateOrder[i] == state)
            return s_StateOrder[i + 1];
    CriticalMsg(LogFmt("No next mission loop state for %d", state), kFile, 0xF1);
    return kMissLoopStart;
}

// Dromed.exe 0x00591990: the "flags" of miss_<n> in the string resource
// missflag, parsed as flag names.
static ulong LoadFlags(int mission)
{
    static const char *const names[] = { "skip", "no_briefing", "no_loadout", "cutscene", "end" };
    char key[32], text[128], *name;
    ulong flags = 0;
    unsigned i;

    sprintf(key, "miss_%d", mission);
    if (!StandInStringFetch("missflag", key, text, sizeof(text)))
        return 0;
    for (name = strtok(text, ", \t"); name != NULL; name = strtok(NULL, ", \t"))
        for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
            if (strcmp(name, names[i]) == 0)
                flags |= 1UL << i;
    return flags;
}

// Dromed.exe 0x00591A40: miss_<n>_next in missflag, else the mission
// after it.
static int LoadNextMission(int mission)
{
    char key[32], text[32];
    int next = 0;

    sprintf(key, "miss_%d_next", mission);
    if (StandInStringFetch("missflag", key, text, sizeof(text)))
        sscanf(text, "%d", &next);
    if (next == 0)
        next = mission + 1;
    return next;
}

// Dromed.exe 0x00591950: back to the checkpoint, keeping the difficulty.
static void RestoreCheckpoint(void)
{
    IQuestData *quest = AppGetObj(IQuestData);
    int difficulty = quest->Get("Difficulty");

    // DarkRestoreCheckpoint() (drksave.cpp, not reconstructed).
    quest->Set("Difficulty", difficulty);
    SafeRelease(quest);
}

// Dromed.exe 0x00591440: one step of the loop.
static void MissionLoopFrame(void)
{
    IQuestData *quest;
    ISimManager *simMan;
    ILoop *loop;

    gMissLoop.state = gMissLoop.next;
    switch (gMissLoop.state) {
    case kMissLoopIntro:
        if (!config_get_raw("skip_intro", NULL, 0)) {
            PushMovieOrBookMode("intro");
            if (!config_get_raw("always_play_intro", NULL, 0))
                config_set_string("skip_intro", "");
        }
        break;
    case kMissLoopMenu:
        SwitchToMainMenuMode(TRUE);
        break;
    case kMissLoopSimReset:
        simMan = AppGetObj(ISimManager);
        simMan->StopSim();
        dbReset();
        // DarkSaveCheckpoint() (drksave.cpp, not reconstructed).
        SafeRelease(simMan);
        break;
    case kMissLoopMetaGame:
        if (config_get_raw("select_missions", NULL, 0))
            SwitchToMetaGameMode(TRUE);
        break;
    case kMissLoopFlags:
        gMissLoop.flags = LoadFlags(gMissLoop.mission);
        gMissLoop.nextMission = LoadNextMission(gMissLoop.mission);
        ThiefLogAlways("mission loop: miss_%d flags 0x%lx, next %d", gMissLoop.mission, gMissLoop.flags,
                       gMissLoop.nextMission);
        if (gMissLoop.flags & kMissionSkip) {
            gMissLoop.mission = gMissLoop.nextMission != 0 ? gMissLoop.nextMission : gMissLoop.mission + 1;
            gMissLoop.next = kMissLoopFlags;
            return;
        }
        break;
    case kMissLoopBriefing:
        if (!(gMissLoop.flags & kMissionNoBriefing))
            PushBriefingMovieMode(gMissLoop.mission);
        break;
    case kMissLoopLoading:
        SwitchToLoadingMode(TRUE);
        break;
    case kMissLoopPrep:
        quest = AppGetObj(IQuestData);
        quest->Delete("MISSION_COMPLETE");
        DarkPrepLevelForDifficulty();
        PlayerCreate();
        // DarkLootPrepMission() (drkloot.cpp, not reconstructed).
        SafeRelease(quest);
        break;
    case kMissLoopLoadout:
        if (!(gMissLoop.flags & kMissionNoLoadout))
            SwitchToLoadoutMode(TRUE);
        break;
    case kMissLoopGame:
        simMan = AppGetObj(ISimManager);
        simMan->StartSim();
        loop = AppGetObj(ILoop);
        loop->ChangeMode(kLoopModePush, DescribeGameMode(0));
        SafeRelease(loop);
        SafeRelease(simMan);
        break;
    case kMissLoopSimStop:
        simMan = AppGetObj(ISimManager);
        simMan->StopSim();
        SafeRelease(simMan);
        break;
    case kMissLoopEndMovie:
        quest = AppGetObj(IQuestData);
        MoviePanel(quest->Get("MISSION_COMPLETE") ? "success.avi" : "death.avi");
        SafeRelease(quest);
        break;
    case kMissLoopDebrief:
        SwitchToDebriefMode(TRUE);
        break;
    case kMissLoopCutscene:
        if (gMissLoop.flags & kMissionCutscene)
            PushCutsceneMovieMode(gMissLoop.mission);
        break;
    case kMissLoopNextMission:
        if (gMissLoop.flags & kMissionEnd) {
            gMissLoop.mission = 1;
            gMissLoop.next = kMissLoopMenu;
            return;
        }
        gMissLoop.mission = gMissLoop.nextMission != 0 ? gMissLoop.nextMission : gMissLoop.mission + 1;
        SetSimTime(0);
        break;
    case kMissLoopRestart:
        gMissLoop.next = kMissLoopSimReset;
        return;
    case kMissLoopRestore:
        RestoreCheckpoint();
        gMissLoop.next = kMissLoopSimReset;
        return;
    case kMissLoopCheckComplete:
        quest = AppGetObj(IQuestData);
        if (!quest->Get("MISSION_COMPLETE")) {
            gMissLoop.next = kMissLoopRestore;
            SafeRelease(quest);
            return;
        }
        SafeRelease(quest);
        break;
    default:
        gMissLoop.next = NextState(gMissLoop.next);
        return;
    }
    gMissLoop.next = NextState(gMissLoop.state);
}

// Dromed.exe 0x00591340: the frames step the loop; entering or resuming
// the mode stops the sim's systems (no flag set).
static eLoopMessageResult MissionLoopReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    switch (message) {
    case kMsgNormalFrame:
    case kMsgPauseFrame:
        MissionLoopFrame();
        break;
    case kMsgEnterMode:
    case kMsgResumeMode:
        SimStateSet(&gMissionSimState);
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x00591300
static ILoopClient *MissionLoopClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    return CreateSimpleLoopClient(MissionLoopReceiveMessage, NULL, desc);
}

// Dromed.exe 0x0077F558
static const sLoopClientDesc MissionLoopClientDesc = {
    &LOOPID_Mission,
    "Mission Loop Client",
    0x4000,
    kMsgEnd | kMsgNormalFrame | kMsgsMode,
    kLCF_Callback,
    { MissionLoopClientFactory },
    { 0, 0, 0, 0 },
    {}
};

// 0x0077F6A8
static tLoopClientID *s_MissionModeClients[] = { &LOOPID_Mission };
static sLoopModeDesc s_MissionLoopMode = {
    { &LOOPMODE_Mission, "Mission Loop Mode" },
    s_MissionModeClients,
    1
};
// 0x009CF700, 0x0077F6B0
static sLoopModeInitParm s_MissionModeInit[] = { { NULL, NULL } };
static sLoopInstantiator s_MissionLoopInstantiator = { &LOOPMODE_Mission, 0, s_MissionModeInit };

// Dromed.exe 0x00591C60
void UnwindToMissionLoop(void)
{
    ILoop *loop = AppGetObj(ILoop);

    loop->ChangeMode(kLoopModeUnwindTo, &s_MissionLoopInstantiator);
    SafeRelease(loop);
}

// Dromed.exe 0x0077F6D0
static Command s_MissionLoopCommands[] = {
    { "mission_loop", FUNC_VOID, (void *)UnwindToMissionLoop, "Return to (or start) the mission loop", HK_ALL },
};

// Dromed.exe 0x00591AE0: the command, the client's factory, the mode.
void MissionLoopInit(void)
{
    ILoopManager *manager;
    ILoopClientFactory *factory;
    static const sLoopClientDesc *descs[] = { &MissionLoopClientDesc, NULL };

    COMMANDS(s_MissionLoopCommands, HK_ALL);
    if (gMissionFactory == (tLoopClientCookie)-1) {
        factory = CreateLoopFactory(descs);
        manager = AppGetObj(ILoopManager);
        manager->AddClientFactory(factory, &gMissionFactory);
        SafeRelease(factory);
        SafeRelease(manager);
    }
    manager = AppGetObj(ILoopManager);
    manager->AddMode(&s_MissionLoopMode);
    SafeRelease(manager);
}

// Dromed.exe 0x00591BF0
void MissionLoopTerm(void)
{
    ILoopManager *manager;

    if (gMissionFactory != (tLoopClientCookie)-1) {
        manager = AppGetObj(ILoopManager);
        manager->RemoveClientFactory(gMissionFactory);
        SafeRelease(manager);
    }
}

// Dromed.exe 0x00591C30
int GetNextMission(void)
{
    return gMissLoop.mission;
}

// Dromed.exe 0x00591C40
void SetNextMission(int mission)
{
    gMissLoop.mission = mission;
}

// Dromed.exe 0x00591C50
sLoopInstantiator *DescribeMissionLoopMode(void)
{
    return &s_MissionLoopInstantiator;
}

// Dromed.exe 0x00591C90: the sim stops; the loop goes on at the main
// menu, the sim reset or the checkpoint's restore (0x0077F6C0).
void MissionLoopReset(int toWhere)
{
    static const int targets[] = { kMissLoopMenu, kMissLoopSimReset, kMissLoopRestore };
    ISimManager *simMan;

    if (toWhere < 0 || toWhere > 2)
        CriticalMsg("to_where >= 0 && to_where < size", kFile, 0x28E);
    simMan = AppGetObj(ISimManager);
    simMan->StopSim();
    gMissLoop.next = targets[toWhere];
    SafeRelease(simMan);
}

// Dromed.exe 0x00591CE0
void PushBriefingMovieMode(int mission)
{
    char name[16];

    sprintf(name, "B%02d", mission);
    PushMovieOrBookMode(name);
}

// Dromed.exe 0x00591D10: "<name>.avi", else the book mode with the
// config's "<name>_text_bg" (or default_text_bg) as its background.
void PushMovieOrBookMode(const char *name)
{
    char movie[16], var[32], background[16] = "";
    char *end;

    sprintf(movie, "%s.avi", name);
    if (MoviePanel(movie))
        return;
    sprintf(var, "%s_text_bg", name);
    if (!config_get_raw(var, background, sizeof(background)))
        config_get_raw("default_text_bg", background, sizeof(background));
    for (end = background + strlen(background) - 1; end >= background && isspace((uchar)*end); --end)
        *end = '\0';
    SwitchToDarkBookMode(TRUE, name, background);
}

// Dromed.exe 0x00591DD0
void PushCutsceneMovieMode(int mission)
{
    char name[16];

    sprintf(name, "CS%02d", mission);
    PushMovieOrBookMode(name);
}

// Dromed.exe 0x00591E00: not while a mission is prepared or played.
int CanChangeDifficultyNow(void)
{
    return gMissLoop.state <= kMissLoopLoading || gMissLoop.state >= kMissLoopEndMovie;
}
