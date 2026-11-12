// Thief PPC: src\framewrk\gameapp.c (Dromed.exe module gameapp.obj), in
// part: the "Game system init" aggregate member, whose init starts the
// command system.
//
// Not reconstructed yet: the rest of its init (the game_mode command and
// the game's commands such as quit_game, the database commands,
// AppAdvise, InitBackup, GameInitGUI) and its end (TermBackup,
// GameTermGUI); its constraint to init after the ui system's member
// (uiapp.cpp, not in the port: the ui is a stand-in).

#include "gameapp.h"

#include "aggmemb.h"
#include "appagg.h"
#include "command.h"

// The member's ID (0x0066EF38).
DEFINE_LG_GUID(UUID_GameSys, 0x346);

// Dromed.exe 0x00415300
static HRESULT GameSysInit(void *)
{
    CommandInit();
    return S_OK;
}

// Dromed.exe 0x00415350
static HRESULT GameSysEnd(void *)
{
    return S_OK;
}

// Dromed.exe 0x00415360
static HRESULT GameSysNothing(void *)
{
    return S_OK;
}

// Dromed.exe 0x00415240
void GameSysCreate(void)
{
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);
    sAggAddInfo info;

    info.pID = &UUID_GameSys;
    info.pszName = "Game system init";
    info.pAggregated = NULL;
    info.pControl = CreateComplexAggregateControl(NULL, GameSysNothing, GameSysNothing, GameSysNothing, GameSysInit,
                                                  GameSysEnd, GameSysNothing);
    info.controlPriority = 0x4000;
    info.pControlConstraints = NULL;
    AddToAggregate(outer, &info, 1);
    info.pControl->Release();
    SafeRelease(outer);
}
