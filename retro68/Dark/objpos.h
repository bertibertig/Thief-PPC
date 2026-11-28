// Thief PPC: src\object\objpos.h: object positions (objpos.cpp), the
// "Position" property: where each concrete object is (its location with
// cell and hint) and how it faces. The property keeps a list of the
// objects whose position changed; ObjPosSynchronize hands them to the
// position listeners once per frame. Usable from C and C++.
#ifndef OBJPOS_H
#define OBJPOS_H

#include "matrixs.h"
#include "objtype.h"
#include "wrobj.h"

// 22 bytes in 1.37 and on disk; the port's compiler pads it to 24.
typedef struct Position {
    Location loc;
    mxs_angvec fac;
} Position;

// A position listener: the object and its position after a change.
typedef void (*ObjPosCB)(ObjID obj, const Position *pos, void *data);

#ifdef __cplusplus
extern "C" {
#endif

void ObjPosInit(void);                                                       // Dromed.exe 0x004276E0
void ObjPosTerm(void);                                                       // Dromed.exe 0x00427AA0
// The object's position (an archetype's: through its donors), NULL when it
// has none.
Position *ObjPosGet(ObjID obj);                                              // Dromed.exe 0x00427120
mxs_vector *ObjPosGetLocVector(ObjID obj);                                   // Dromed.exe 0x00427180
// A concrete object's stored position, without the property's checks.
Position *ObjPosGetUnsafe(ObjID obj);                                        // Dromed.exe 0x00427520
// Moves and turns the object; its old cell becomes the hint.
void ObjPosUpdate(ObjID obj, const mxs_vector *pos, const mxs_angvec *fac);  // Dromed.exe 0x004271E0
void ObjPosUpdateUnsafe(ObjID obj, const mxs_vector *pos, const mxs_angvec *fac); // Dromed.exe 0x00427420
void ObjPosCopyUpdate(ObjID obj, const Position *pos);                       // Dromed.exe 0x00427500
void ObjRotate(ObjID obj, const mxs_angvec *fac);                            // Dromed.exe 0x00427290
void ObjTranslate(ObjID obj, const mxs_vector *pos);                         // Dromed.exe 0x00427300
void ObjPosSetLocation(ObjID obj, const Location *loc);                      // Dromed.exe 0x00427390
void ObjForceReref(ObjID obj);                                               // Dromed.exe 0x00427570
void ObjPosTouch(ObjID obj);                                                 // Dromed.exe 0x004275F0
void ObjPosListen(ObjPosCB func, void *data);                                // Dromed.exe 0x00427640
void ObjPosSynchronize(void);                                                // Dromed.exe 0x004276D0
void ObjDeleteAllRefs(void);                                                 // Dromed.exe 0x00427B00
void ObjBuildAllRefs(void);                                                  // Dromed.exe 0x00427B30

#ifdef __cplusplus
}
#endif

#endif
