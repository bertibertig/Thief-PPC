// Thief PPC: src\physics\physapi.h and phmoapi.h (part): the physics'
// interface by object, the part the camera (camera.c) and the player
// (plyrloop.cpp, drkgame.cpp) use. Usable from C and C++.
//
// Port: the port's physics has one model, the player's (phmod.h,
// g_pPlayerModel); every object other than gPlayerObj has no physics. Its
// facing is a heading on the model (the model's rotation, tz) and a pitch
// on the head submodel (its rotation, ty), as in 1.37 after
// playerHeadControl has moved the head's turn onto the body.
#ifndef PHYSAPI_H
#define PHYSAPI_H

#include "matrixs.h"
#include "objtype.h"

#ifdef __cplusplus
extern "C" {
#endif

int PhysObjHasPhysics(ObjID obj);                                           // Dromed.exe 0x0052B250
void PhysGetSubModLocation(ObjID obj, int subModId, mxs_vector *loc);       // Dromed.exe 0x0052A1A0
void PhysGetModRotation(ObjID obj, mxs_angvec *ang);                        // Dromed.exe 0x0052A2A0
void PhysGetSubModRotation(ObjID obj, int subModId, mxs_angvec *ang);       // Dromed.exe 0x0052A450
void PhysSetSubModRotation(ObjID obj, int subModId, const mxs_angvec *ang); // Dromed.exe 0x0052A300
void PhysSetVelocity(ObjID obj, const mxs_vector *velocity);                // Dromed.exe 0x0052A600
// The model of the player as 1.37's player create hook makes it
// (drkgame.cpp), at the object's position. Port: nothing when the object
// has no position yet (the camera's start places it, UnportedGame.cpp).
void PhysCreateDefaultPlayerObj(ObjID obj);                                 // Dromed.exe 0x0052D190
// phmoapi.cpp: the eye 0.8 above pos and the head tilted along the neck.
void PhysAdjustPlayerHead(mxs_vector *pos, mxs_angvec *ang);                // Dromed.exe 0x00530650

#ifdef __cplusplus
}
#endif

#endif
