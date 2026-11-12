// Thief PPC: stand-ins for the simulation systems that are not
// reconstructed yet (UnportedSim.h).

#include "UnportedSim.h"

#include "questapi.h"
#include "thief_platform.h"

void StandInSendScriptMsg(ObjID obj, const char *name)
{
    ThiefLog("sim: script message %s to %d (no script manager yet)", name, obj);
}

void StandInSendDifficultyMsg(ObjID obj, int difficulty)
{
    ThiefLog("sim: Difficulty %d to %d (no script manager yet)", difficulty, obj);
}

void StandInSimScriptMsg(unsigned long kind)
{
    ThiefLog("sim: Sim message (sim message 0x%lx) to all objects (no script manager yet)", kind);
}

void StandInObjSetSelfLocked(ObjID obj, int locked)
{
    ThiefLog("sim: lock %d of %d (no lock system yet)", locked != 0, obj);
}

void StandInDoorSlam(ObjID obj, int closed)
{
    ThiefLog("sim: door %d slams %s (no doors yet)", obj, closed ? "closed" : "open");
}

void StandInDestroyContents(IObjectSystem *, ObjID obj)
{
    ThiefLog("sim: contents of %d stay (no containment yet)", obj);
}

// questapi.h: sQuestMsg "QuestChange" (quesscpt.cpp) through
// IScriptMan::SendMessage.
void QuestSendChangeMsg(ObjID obj, const char *name, int oldValue, int newValue)
{
    ThiefLog("sim: QuestChange %s %d -> %d to %d (no script manager yet)", name, oldValue, newValue, obj);
}
