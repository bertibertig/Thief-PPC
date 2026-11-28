// Thief PPC: src\script\quesscpt.cpp (Dromed.exe module quesscpt.obj),
// part: the persistence of sQuestMsg (quesscpt.h). The quest script
// service (cQuestSrv) follows with the services (critical-path 3.3).

#include "quesscpt.h"

// Dromed.exe 0x004CC810: the factory returns the sPersistent part.
static sPersistent *g_PersistFactorysQuestMsg()
{
    return new sQuestMsg;
}

// Dromed.exe 0x004CC880 (the registration's static constructor)
static sPersistReg g_PersistRegsQuestMsg(g_PersistFactorysQuestMsg, "sQuestMsg");

// Dromed.exe 0x004CC8B0
const char *sQuestMsg::GetName()
{
    return "sQuestMsg";
}

// Dromed.exe 0x005CD060 (folded): only the base message and the version.
BOOL sQuestMsg::Persistence()
{
    if (!sScrMsg::Persistence() || PersistentVersion(kQuestMsgVer) != kQuestMsgVer)
        return FALSE;
    return TRUE;
}
