// Thief PPC: src\object\objremap.h: the table that maps the object IDs in
// a file being loaded to the IDs they get in the running database.
#ifndef OBJREMAP_H
#define OBJREMAP_H

#include "objtype.h"

struct ITagFile;

void ClearObjMappingTable();
// Writes the "OBJ_MAP" block: every named abstract object's ID and name.
void SaveObjMappingTable(ITagFile *file);
// Reads "OBJ_MAP": each saved ID maps to the object of that name now
// (missing archetypes are made under "Missing").
void LoadObjMappingTable(ITagFile *file);
void AddObjMappingToTable(ObjID target, ObjID source);
ObjID ObjRemapOnLoad(ObjID obj);

#endif
