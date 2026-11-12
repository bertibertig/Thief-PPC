// Thief PPC: src\dark\drkmislp.h: the mission loop (drkmislp.cpp), the
// mode under every other while the game runs: its client walks the
// game's states (intro, main menu, briefing, loading, the game mode,
// debriefing, the next mission), pushing a mode for each. The panels
// come back to it with UnwindToMissionLoop.
#ifndef DRKMISLP_H
#define DRKMISLP_H

#include "looptype.h"

DECLARE_LG_GUID(LOOPID_Mission);
DECLARE_LG_GUID(LOOPMODE_Mission);

// MissionLoopReset's targets.
enum eMissionLoopReset {
    kMissLoopResetMainMenu,   // the main menu
    kMissLoopResetMission,    // the sim stops, the next mission starts
    kMissLoopResetRestore     // the checkpoint comes back, then the mission
};

void MissionLoopInit(void);
void MissionLoopTerm(void);
int GetNextMission(void);
void SetNextMission(int mission);
sLoopInstantiator *DescribeMissionLoopMode(void);
void UnwindToMissionLoop(void);
void MissionLoopReset(int toWhere);
void PushBriefingMovieMode(int mission);
void PushMovieOrBookMode(const char *name);
void PushCutsceneMovieMode(int mission);
int CanChangeDifficultyNow(void);

#endif
