// Thief PPC: stand-ins for the simulation systems the critical path's
// later steps bring (UnportedSim.cpp): doors (step 4), locks and
// containment (step 5), AI (step 6). Each logs what the original would
// do, so a test sees when one is reached. (The script messages went to the script
// manager with step 3.2.)
#ifndef UNPORTEDSIM_H
#define UNPORTEDSIM_H

#include "iobjsys.h"

// lockprop.cpp ObjSetSelfLocked.
void StandInObjSetSelfLocked(ObjID obj, int locked);
// doorphys.cpp DoorSlamClosed / DoorSlamOpen.
void StandInDoorSlam(ObjID obj, int closed);
// Destroys what obj contains (IContainSys::IterStart, the contained
// objects destroyed one by one).
void StandInDestroyContents(IObjectSystem *objSys, ObjID obj);
// aiman.cpp ObjIsAI (Dromed.exe 0x0046AAC0): TRUE for an object with an
// AI. No AI yet (step 6): always FALSE, without a log line (the room
// system asks on every room change).
BOOL StandInObjIsAI(ObjID obj);

#endif
