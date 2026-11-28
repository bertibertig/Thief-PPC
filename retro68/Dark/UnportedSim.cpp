// Thief PPC: stand-ins for the simulation systems that are not
// reconstructed yet (UnportedSim.h).

#include "UnportedSim.h"

#include "thief_platform.h"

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

BOOL StandInObjIsAI(ObjID)
{
    return FALSE;
}
