// Thief PPC: src\doorphys.h: the doors' physics (doorphys.cpp): a door
// opens or closes by a velocity control on its physics model (a turn
// about its axis for a RotDoor, a slide along it for a TransDoor) and
// stops at the limit its open or closed position puts on the model; its
// status (doorprop.h eDoorStatus) goes with it, and each change sends the
// door a door message (drscrpt.h sDoorMsg).
#ifndef DOORPHYS_H
#define DOORPHYS_H

#include "objtype.h"

// DoorPhysActivate's action.
#define DOORPHYS_TOGGLE 0
#define DOORPHYS_OPEN 1
#define DOORPHYS_CLOSE 2

int DoorPhysActivate(ObjID obj, int action);   // Dromed.exe 0x004B69A0
void DoorPhysAbort(ObjID obj);                  // Dromed.exe 0x004B6AD0
int GetDoorStatus(ObjID obj);                   // Dromed.exe 0x004B6BC0
int IsDoor(ObjID obj);                          // Dromed.exe 0x004B78E0
float GetDoorPushMass(ObjID obj);               // Dromed.exe 0x004B79D0
int DoorHardLimits(ObjID obj);                  // Dromed.exe 0x004B79F0
void UpdateDoorBrush(ObjID obj);                // Dromed.exe 0x004B6C00
void UpdateDoorPhysics(ObjID obj);              // Dromed.exe 0x004B6CF0
void GenerateBaseDoorLocations(ObjID obj);      // Dromed.exe 0x004B7000

// The limits' callbacks (phmod.h PhysLimitCallback): TRUE when the door
// stopped there.
int RotDoorOpenCallback(ObjID obj);             // Dromed.exe 0x004B5D90
int RotDoorCloseCallback(ObjID obj);            // Dromed.exe 0x004B60B0
int TransDoorOpenCallback(ObjID obj);           // Dromed.exe 0x004B6210
int TransDoorClosedCallback(ObjID obj);         // Dromed.exe 0x004B6330

// physapi.cpp PhysRegisterOBBDefault (Dromed.exe 0x0052B140): a door
// without a model gets a default OBB. Port: not made (the models come
// from PHYS_SYSTEM only, critical path step 4.3); logged.
void PhysRegisterOBBDefault(ObjID obj);

#endif
