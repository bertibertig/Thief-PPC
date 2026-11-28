// Thief PPC: stand-ins for the panel modes (UnportedPanels.h).
//
// In 1.37 each panel is a loop mode of its own (cDarkPanel, drkpanl.cpp)
// that draws itself and returns to the mission loop: the New Game screen
// with SetNextMission, MissionLoopReset and UnwindToMissionLoop, the
// loading screen with UnwindToMissionLoop after the database load, a
// movie with the end of its mode. The port pushes one stand-in mode for
// all of them; its client runs the panel's stand-in in its first frame
// (the menus are modal, UnportedMenu.cpp; the movie plays synchronously
// through the platform's player) and then does what the panel does at
// its end.
//
// Not reconstructed: the metagame, the loadout, the debriefing and the
// book mode (logged and left at once).

#include "UnportedPanels.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ddraw.h"
#include "win32.h"

#include "appagg.h"
#include "campaign.h"
#include "cfgtool.h"
#include "config.h"
#include "drkmislp.h"
#include "filestrm.h"
#include "filevar.h"
#include "loopapi.h"
#include "movie.h"
#include "PortDebug.h"
#include "questapi.h"
#include "resstr.h"
#include "storezip.h"
#include "thief_platform.h"
#include "UnportedGame.h"
#include "UnportedMenu.h"
#include "UnportedMission.h"

DEFINE_LG_GUID(LOOPID_StandInPanel, 0x344);
DEFINE_LG_GUID(LOOPMODE_StandInPanel, 0x345);

// A panel's work in its first frame; FALSE when the panel's mode simply
// ends (EndMode), TRUE when it changed the modes itself.
typedef int (*tStandInPanelFunc)(void);

struct sStandInPanel {
    tStandInPanelFunc func;
    int done;
};

static eLoopMessageResult StandInPanelReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    sStandInPanel *panel = (sStandInPanel *)context;
    ILoop *loop;

    switch (message) {
    case kMsgNormalFrame:
        if (panel->done)
            break;
        panel->done = TRUE;
        if (!panel->func()) {
            loop = AppGetObj(ILoop);
            loop->EndMode(0);
            SafeRelease(loop);
        }
        break;
    case kMsgEnd:
        delete panel;
        break;
    }
    return kLoopDispatchContinue;
}

static ILoopClient *StandInPanelFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    sStandInPanel *panel = new sStandInPanel;

    panel->func = (tStandInPanelFunc)data;
    panel->done = FALSE;
    return CreateSimpleLoopClient(StandInPanelReceiveMessage, panel, desc);
}

static const sLoopClientDesc StandInPanelClientDesc = {
    &LOOPID_StandInPanel,
    "Stand-in panel",
    0x4000,
    kMsgEnd | kMsgNormalFrame,
    kLCF_Callback,
    { StandInPanelFactory },
    { 0, 0, 0, 0 },
    {}
};

static tLoopClientID *s_PanelModeClients[] = { &LOOPID_StandInPanel };
static sLoopModeDesc s_PanelMode = { { &LOOPMODE_StandInPanel, "Stand-in Panel Mode" }, s_PanelModeClients, 1 };

static void PushPanel(int push, tStandInPanelFunc func, const char *name)
{
    static int added;
    static const sLoopClientDesc *descs[] = { &StandInPanelClientDesc, NULL };
    sLoopModeInitParm init[] = { { &LOOPID_StandInPanel, (tLoopClientData)func }, { NULL, NULL } };
    sLoopInstantiator instantiator = { &LOOPMODE_StandInPanel, 0, init };
    ILoopManager *manager;
    ILoopClientFactory *factory;
    tLoopClientCookie cookie;
    ILoop *loop;

    if (!added) {
        manager = AppGetObj(ILoopManager);
        factory = CreateLoopFactory(descs);
        manager->AddClientFactory(factory, &cookie);
        manager->AddMode(&s_PanelMode);
        SafeRelease(factory);
        SafeRelease(manager);
        added = TRUE;
    }
    ThiefLogAlways("panel: %s", name);
    loop = AppGetObj(ILoop);
    loop->ChangeMode(push ? kLoopModePush : kLoopModeSwitch, &instantiator);
    SafeRelease(loop);
}

// ---------------------------------------------------------------- resources

cZipStorage *StandInOpenArchive(const char *name)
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

// One string table's text, read once.
static char *ReadStringTable(const char *table)
{
    static char s_Table[16];
    static char *s_pText;
    char name[24];
    cZipStorage *zip;
    IStoreStream *stream;
    long size;
    unsigned i;

    if (s_pText != NULL && strcmp(s_Table, table) == 0)
        return s_pText;
    f_free(s_pText);
    s_pText = NULL;
    for (i = 0; table[i] != '\0' && i < sizeof(name) - 5; ++i)
        name[i] = (char)toupper((uchar)table[i]);
    strcpy(name + i, ".STR");
    zip = StandInOpenArchive("strings.crf");
    stream = zip ? zip->OpenStream(name, 0) : NULL;
    if (stream == NULL) {
        ThiefLogAlways("strings: %s not in strings.crf", name);
        SafeRelease(zip);
        return NULL;
    }
    size = stream->GetSize();
    s_pText = (char *)f_malloc((size_t)size + 1);
    stream->Read(size, s_pText);
    s_pText[size] = 0;
    stream->Close();
    stream->Release();
    zip->Release();
    strncpy(s_Table, table, sizeof(s_Table) - 1);
    return s_pText;
}

int StandInStringFetch(const char *table, const char *key, char *value, int size)
{
    const char *text = ReadStringTable(table), *line, *quote, *end;
    size_t length = strlen(key);
    int n;

    if (text == NULL)
        return FALSE;
    for (line = text; *line != '\0'; line = *end ? end + 1 : end) {
        end = line + strcspn(line, "\r\n");
        if (strncmp(line, key, length) != 0 || line[length] != ':')
            continue;
        if ((quote = (const char *)memchr(line, '"', end - line)) == NULL)
            return FALSE;
        for (n = 0, ++quote; quote < end && *quote != '"' && n < size - 1; ++quote)
            value[n++] = *quote;
        value[n] = '\0';
        return TRUE;
    }
    return FALSE;
}

// The string resources bound so far ("relpath/TABLE"), and the archives
// they come from, open for the next binds.
struct sStandInStringRes {
    char key[48];
    cStringResource *res;
};

struct sStandInArchive {
    char name[32];
    cZipStorage *zip;
};

static IStoreStream *OpenLanguageStream(cZipStorage *zip, const char *name)
{
    char lang[32];
    IStore *sub;
    IStoreStream *stream = NULL;
    int n;

    if (config_get_raw("language", lang, sizeof(lang))) {
        lang[sizeof(lang) - 1] = '\0';
        for (n = (int)strlen(lang); n > 0 && isspace((uchar)lang[n - 1]); --n)
            lang[n - 1] = '\0';
        if (lang[0] != '\0' && (sub = zip->GetSubstorage(lang, FALSE)) != NULL) {
            stream = sub->OpenStream(name, 0);
            sub->Release();
        }
    }
    if (stream == NULL)
        stream = zip->OpenStream(name, 0);
    return stream;
}

cStringResource *StandInBindStringRes(const char *table, const char *relpath)
{
    static sStandInStringRes s_Res[24];
    static sStandInArchive s_Archives[4];
    static int s_nRes, s_nArchives;
    char key[48], name[24], crf[32];
    cZipStorage *zip = NULL;
    IStoreStream *stream;
    cStringResource *res = NULL;
    unsigned i;
    int n;

    if (table == NULL || relpath == NULL)
        return NULL;
    for (i = 0; table[i] != '\0' && i < sizeof(name) - 5; ++i)
        name[i] = (char)toupper((uchar)table[i]);
    strcpy(name + i, ".STR");
    snprintf(key, sizeof(key), "%s/%s", relpath, name);
    for (n = 0; n < s_nRes; ++n)
        if (strcasecmp(s_Res[n].key, key) == 0)
            return s_Res[n].res;
    snprintf(crf, sizeof(crf), "%s.crf", relpath);
    for (n = 0; n < s_nArchives; ++n)
        if (strcasecmp(s_Archives[n].name, crf) == 0)
            break;
    if (n < s_nArchives) {
        zip = s_Archives[n].zip;
    } else if (s_nArchives < (int)(sizeof(s_Archives) / sizeof(s_Archives[0]))) {
        zip = StandInOpenArchive(crf);
        strcpy(s_Archives[s_nArchives].name, crf);
        s_Archives[s_nArchives++].zip = zip;
    }
    if (zip != NULL && (stream = OpenLanguageStream(zip, name)) != NULL) {
        res = new cStringResource;
        if (!res->Load(stream)) {
            delete res;
            res = NULL;
        }
        stream->Close();
        stream->Release();
    }
    if (res != NULL)
        ThiefLog("strings: %s, %d strings", key, res->Count());
    else
        ThiefLogAlways("strings: %s not found", key);
    if (s_nRes < (int)(sizeof(s_Res) / sizeof(s_Res[0]))) {
        strcpy(s_Res[s_nRes].key, key);
        s_Res[s_nRes++].res = res;
    }
    return res;
}

// ---------------------------------------------------------------- new game

void UnportedNewGame(int mission, int difficulty, int unwind)
{
    ICampaign *campaign = AppGetObj(ICampaign);
    IQuestData *quest;

    // cNewGame::OnButtonList (drkmenu.cpp, Dromed.exe 0x00591040)
    campaign->New();
    SafeRelease(campaign);
    quest = AppGetObj(IQuestData);
    quest->Create("Difficulty", difficulty, kQuestDataCampaign);
    SafeRelease(quest);
    ThiefLogAlways("panel: new game, mission %d, difficulty %d", mission, difficulty);
    SetNextMission(mission);
    MissionLoopReset(kMissLoopResetMission);
    if (unwind)
        UnwindToMissionLoop();
}

// ---------------------------------------------------------------- panels

static void PlayIntroNow(void)
{
    char path[256];

    if (!config_get_raw("no_movies", NULL, 0) && find_file_in_config_path(path, "intro.avi", "movie_path"))
        MoviePlaySynchronous(path);
}

// drkmenu.cpp's main menu and New Game screen: Start Training starts
// mission 1, Skip Training mission 2; Quit ends the game.
static int MainMenuPanel(void)
{
    IDirectDraw *directDraw;
    IDirectDrawSurface *primary;
    cZipStorage *zip;
    ILoop *loop;
    int mission = 0, difficulty = 0;

    UnportedGameDisplay(&directDraw, &primary);
    if (primary != NULL && (zip = StandInOpenArchive("intrface.crf")) != NULL) {
        mission = StandInMenus(directDraw, primary, zip, PlayIntroNow, &difficulty);
        zip->Release();
    }
    if (mission == 0) {
        loop = AppGetObj(ILoop);
        loop->EndAllModes(0);
        SafeRelease(loop);
        return TRUE;
    }
    UnportedNewGame(mission, difficulty, TRUE);
    return TRUE;
}

// drkdebrf.cpp cLoading: the mission's database load, then back to the
// mission loop; a failed load goes to the main menu.
static int LoadingPanel(void)
{
    int mission = GetNextMission();

    ThiefLogAlways("panel: loading miss%d.mis", mission);
    if (!StandInLoadMission(mission))
        MissionLoopReset(kMissLoopResetMainMenu);
    UnwindToMissionLoop();
    return TRUE;
}

static int NotReconstructedPanel(void)
{
    return FALSE;
}

// The movie panel's path (panltool.cpp 0x007DBDB8).
static char s_MoviePath[256];

static int MoviePanelPlay(void)
{
    MoviePlaySynchronous(s_MoviePath);
    return FALSE;
}

void SwitchToMainMenuMode(int push)
{
    PushPanel(push, MainMenuPanel, "main menu");
}

void SwitchToMetaGameMode(int push)
{
    PushPanel(push, NotReconstructedPanel, "metagame (not reconstructed)");
}

void SwitchToLoadingMode(int push)
{
    PushPanel(push, LoadingPanel, "loading");
}

void SwitchToLoadoutMode(int push)
{
    PushPanel(push, NotReconstructedPanel, "loadout (not reconstructed)");
}

void SwitchToDebriefMode(int push)
{
    PushPanel(push, NotReconstructedPanel, "debriefing (not reconstructed)");
}

void SwitchToDarkBookMode(int push, const char *name, const char *background)
{
    ThiefLogAlways("panel: book %s on \"%s\" (not reconstructed)", name, background);
    PushPanel(push, NotReconstructedPanel, "book");
}

// panltool.cpp 0x004BE9F0. Port: with ppc_mission (the test hooks) every
// movie is left out.
int MoviePanel(const char *name)
{
    if (config_get_raw("no_movies", NULL, 0))
        return FALSE;
    if (!find_file_in_config_path(s_MoviePath, name, "movie_path"))
        return FALSE;
    if (PortDebugMission() != 0) {
        ThiefLogAlways("panel: movie %s left out (ppc_mission)", name);
        return TRUE;
    }
    PushPanel(TRUE, MoviePanelPlay, name);
    return TRUE;
}
