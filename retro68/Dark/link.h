// Thief PPC: src\object\link.h: the link calls of the game code.
#ifndef LINK_H
#define LINK_H

#include "linkbase.h"

struct ILinkQuery;

HRESULT LinkDestroy(LinkID id);
// rel 0: every relation.
ILinkQuery *LinkQuery(ObjID source, ObjID dest, RelationID rel);
// Removes the links of query and releases it.
HRESULT LinkDestroyMany(ILinkQuery *query);

#endif
