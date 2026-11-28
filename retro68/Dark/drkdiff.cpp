// Thief PPC: src\dark\drkdiff.cpp: the difficulty properties and
// DarkPrepLevelForDifficulty. Each property is a quest variable property
// on "Difficulty" (no inheritance, copied to new objects): bit n set
// means "on difficulty n".
//
// The locks, doors and containment are stand-ins (UnportedSim.cpp) until
// their systems are reconstructed; the script messages go through the
// script manager (IScriptMan). Left out: the
// editor command process_difficulty (DarkDifficultyInit registers it).

#include "drkdiff.h"

#include <stdio.h>

#include "appagg.h"
#include "diffscrm.h"
#include "iobjsys.h"
#include "questapi.h"
#include "questprp.h"
#include "scrptapi.h"
#include "UnportedSim.h"

static const char kDifficultyVar[] = "Difficulty";

// Dromed.exe 0x0077E530 .. 0x0077E5F0
static const sPropertyDesc kDiffDestroyDesc = { "DiffDestroy", 0x11, NULL, 0, 0, { "Difficulty", "Destroy", NULL } };
static const sPropertyDesc kDiffLockDesc = { "DiffLock", 0x11, NULL, 0, 0, { "Difficulty", "Lock (Unlock)", NULL } };
static const sPropertyDesc kDiffCloseDesc = { "DiffClose", 0x11, NULL, 0, 0,
                                              { "Difficulty", "Close (Open) Door", NULL } };
static const sPropertyDesc kDiffTurnOnDesc = { "DiffTurnOn", 0x11, NULL, 0, 0,
                                               { "Difficulty", "Turn On (Off)", NULL } };
static const sPropertyDesc kDiffScriptDesc = { "DiffScript", 0x11, NULL, 0, 0, { "Difficulty", "Script", NULL } };

static IQuestVarProperty *gpDiffDestroy; // 0x009CF66C
static IQuestVarProperty *gpDiffLock;    // 0x009CF670
static IQuestVarProperty *gpDiffClose;   // 0x009CF674
static IQuestVarProperty *gpDiffTurnOn;  // 0x009CF678
static IQuestVarProperty *gpDiffScript;  // 0x009CF67C

// Dromed.exe 0x0058CFD0
void DarkDifficultyInit(void)
{
    gpDiffDestroy = CreateQuestVarProperty(kDifficultyVar, &kDiffDestroyDesc, kPropertyImplLlist);
    gpDiffLock = CreateQuestVarProperty(kDifficultyVar, &kDiffLockDesc, kPropertyImplLlist);
    gpDiffClose = CreateQuestVarProperty(kDifficultyVar, &kDiffCloseDesc, kPropertyImplLlist);
    gpDiffTurnOn = CreateQuestVarProperty(kDifficultyVar, &kDiffTurnOnDesc, kPropertyImplLlist);
    gpDiffScript = CreateQuestVarProperty(kDifficultyVar, &kDiffScriptDesc, kPropertyImplLlist);
}

// Dromed.exe 0x0058D060
void DarkDifficultyTerm(void)
{
    SafeRelease(gpDiffScript);
    SafeRelease(gpDiffDestroy);
    SafeRelease(gpDiffLock);
    SafeRelease(gpDiffTurnOn);
    SafeRelease(gpDiffClose);
}

// Dromed.exe 0x0058D0F0: the matching concrete objects and their
// contents, destroyed while the object system is locked.
static void DestroyObjects(void)
{
    IObjectSystem *objSys = AppGetObj(IObjectSystem);
    IObjectQuery *query;
    ObjID obj;

    objSys->Lock();
    query = gpDiffDestroy->QueryAllMatches(kQVarMatch);
    while (!query->Done()) {
        obj = query->Object();
        if (obj > 0) {
            StandInDestroyContents(objSys, obj);
            objSys->Destroy(obj);
        }
        query->Next();
    }
    objSys->Unlock();
    SafeRelease(query);
    SafeRelease(objSys);
}

// Dromed.exe 0x0058D1B0
static void LockObjects(void)
{
    sPropertyObjIter iter;
    ObjID obj;

    gpDiffLock->IterStart(&iter);
    while (gpDiffLock->IterNext(&iter, &obj)) {
        if (obj > 0)
            StandInObjSetSelfLocked(obj, gpDiffLock->Matches(obj));
    }
    gpDiffLock->IterStop(&iter);
}

// Dromed.exe 0x0058D230, 0x0058D2B0
static void CloseDoors(void)
{
    sPropertyObjIter iter;
    ObjID obj;

    gpDiffClose->IterStart(&iter);
    while (gpDiffClose->IterNext(&iter, &obj)) {
        if (obj > 0)
            StandInDoorSlam(obj, gpDiffClose->Matches(obj) != 0);
    }
    gpDiffClose->IterStop(&iter);
}

// Dromed.exe 0x0058D2E0: "TurnOn" or "TurnOff" (a plain sScrMsg) to each
// concrete object of the property.
static void TurnOnObjects(void)
{
    sPropertyObjIter iter;
    IScriptMan *scriptMan;
    ObjID obj;

    gpDiffTurnOn->IterStart(&iter);
    while (gpDiffTurnOn->IterNext(&iter, &obj)) {
        if (obj > 0) {
            scriptMan = AppGetObj(IScriptMan);
            sScrMsg msg(obj, gpDiffTurnOn->Matches(obj) ? "TurnOn" : "TurnOff");

            scriptMan->SendMessage(&msg, NULL);
            SafeRelease(scriptMan);
        }
    }
    gpDiffTurnOn->IterStop(&iter);
}

// Dromed.exe 0x0058D470: "Difficulty" (sDiffScrMsg) with the difficulty
// to each concrete object the DiffScript property matches.
static void TellScripts(void)
{
    IScriptMan *scriptMan = AppGetObj(IScriptMan);
    IQuestData *quest = AppGetObj(IQuestData);
    int difficulty = quest->Get(kDifficultyVar);
    IObjectQuery *query = gpDiffScript->QueryAllMatches(kQVarMatch);
    ObjID obj;

    while (!query->Done()) {
        obj = query->Object();
        if (obj > 0) {
            sDiffScrMsg msg(obj, difficulty);

            scriptMan->SendMessage(&msg, NULL);
        }
        query->Next();
    }
    SafeRelease(query);
    SafeRelease(quest);
    SafeRelease(scriptMan);
}

// Dromed.exe 0x0058D6A0: FALSE when GOAL_MIN_DIFF_n is above or
// GOAL_MAX_DIFF_n below the difficulty.
static int GoalValidForDifficulty(IQuestData *quest, int goal, int difficulty)
{
    char name[64];

    sprintf(name, "GOAL_MIN_DIFF_%d", goal);
    if (quest->Exists(name) && difficulty < quest->Get(name))
        return FALSE;
    sprintf(name, "GOAL_MAX_DIFF_%d", goal);
    if (quest->Exists(name) && quest->Get(name) < difficulty)
        return FALSE;
    return TRUE;
}

// Dromed.exe 0x0058D5A0: the goals 0, 1, ... while GOAL_STATE_n exists;
// one the difficulty has no use for is set to state 2 and hidden.
static void PrepGoals(void)
{
    IQuestData *quest = AppGetObj(IQuestData);
    int difficulty = quest->Get(kDifficultyVar), goal;
    char name[64];

    for (goal = 0;; ++goal) {
        sprintf(name, "GOAL_STATE_%d", goal);
        if (!quest->Exists(name))
            break;
        if (!GoalValidForDifficulty(quest, goal, difficulty)) {
            quest->Set(name, 2);
            sprintf(name, "GOAL_VISIBLE_%d", goal);
            quest->Set(name, 0);
        }
    }
    SafeRelease(quest);
}

// Dromed.exe 0x0058D0D0
void DarkPrepLevelForDifficulty(void)
{
    DestroyObjects();
    LockObjects();
    CloseDoors();
    TurnOnObjects();
    TellScripts();
    PrepGoals();
}
