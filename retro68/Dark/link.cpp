// Thief PPC: src\object\link.cpp: the link calls of the game code.

#include "link.h"

#include "linkman.h"
#include "lnkquery.h"

// Dromed.exe 0x004E68D0
HRESULT LinkDestroy(LinkID id)
{
    return g_pLinkMan->Remove(id);
}

// Dromed.exe 0x004E68F0
ILinkQuery *LinkQuery(ObjID source, ObjID dest, RelationID rel)
{
    return g_pLinkMan->Query(source, dest, rel);
}

// Dromed.exe 0x004E6910
HRESULT LinkDestroyMany(ILinkQuery *query)
{
    for (; !query->Done(); query->Next())
        LinkDestroy(query->ID());
    SafeRelease(query);
    return S_OK;
}
