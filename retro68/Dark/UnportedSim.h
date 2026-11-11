// Thief PPC: stand-ins for the simulation systems the critical path's
// later steps bring (UnportedSim.cpp): script messages (script manager,
// step 3), doors (step 4), locks and containment (step 5). Each logs
// what the original would do, so a test sees when one is reached.
#ifndef UNPORTEDSIM_H
#define UNPORTEDSIM_H

#include "iobjsys.h"

// IScriptMan::SendMessage of a plain sScrMsg (name to obj).
void StandInSendScriptMsg(ObjID obj, const char *name);
// sDiffScrMsg: "Difficulty" with the difficulty to obj.
void StandInSendDifficultyMsg(ObjID obj, int difficulty);
// lockprop.cpp ObjSetSelfLocked.
void StandInObjSetSelfLocked(ObjID obj, int locked);
// doorphys.cpp DoorSlamClosed / DoorSlamOpen.
void StandInDoorSlam(ObjID obj, int closed);
// Destroys what obj contains (IContainSys::IterStart, the contained
// objects destroyed one by one).
void StandInDestroyContents(IObjectSystem *objSys, ObjID obj);

#endif
