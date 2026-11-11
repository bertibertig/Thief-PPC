// Thief PPC: src\object\osysbase.h: the object ID space of objsys.cpp,
// for the modules that test objects directly. One bit per ID from
// gMinObjID up to gMaxObjID (both multiples of 8, from obj_min/obj_max).
#ifndef OSYSBASE_H
#define OSYSBASE_H

#include "objtype.h"

extern ObjID gMinObjID;          // Dromed.exe 0x006A9D74
extern ObjID gMaxObjID;          // Dromed.exe 0x006A9D70
extern uchar *BaseActiveArray;   // Dromed.exe 0x007BA4AC

#define ObjActiveIdx(i) ((i) / 8)
#define ObjActiveMask(i) (1 << ((i) % 8))
#define BaseActiveElem(obj) (BaseActiveArray[ObjActiveIdx((obj) - gMinObjID)])
#define BaseActiveMask(obj) ObjActiveMask((obj) - gMinObjID)
// No range check: the ID must lie in the space.
#define ObjExists(obj) ((BaseActiveElem(obj) & BaseActiveMask(obj)) != 0)

#endif
