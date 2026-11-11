// Thief PPC: src\object\traitlnk.h and traitln_.h: the MetaProp relation
// (object -> archetype with priority 0, object -> metaproperty with its
// priority) and its table of each object's links in priority order.
#ifndef TRAITLNK_H
#define TRAITLNK_H

#include "linkset.h"

#define LINK_METAPROP_NAME "MetaProp"

// Dromed.exe 0x007E0D08 (gMetaPropRelID)
extern RelationID gMetaPropRelID;

// Makes the relation; its source database owns the table.
void InitTraitRelations();
// obj's MetaProp links, highest priority first; NULL if it has none.
cLinkSet *GetObjectMetaPropLinks(ObjID obj);

#endif
