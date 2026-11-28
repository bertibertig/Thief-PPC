// Thief PPC: src\script\quesscpt.cpp (Dromed.exe module quesscpt.obj):
// the persistence of sQuestMsg and the quest script service (quesscpt.h),
// a static service registered with the script manager. Each method gets
// the quest data from the aggregate and releases it again.

#include "quesscpt.h"

#include "appagg.h"
#include "questapi.h"

// LG's interface ID (0x00685480 in 1.37).
DEFINE_LG_GUID(IID_IQuestScriptService, 0x152);

class cQuestSrv : public cScriptServiceImplBase<IQuestScriptService, &IID_IQuestScriptService> {
public:
    // Dromed.exe 0x004CC640: always TRUE.
    virtual BOOL SubscribeMsg(object obj, const char *pszName, int type)
    {
        IQuestData *questData = AppGetObj(IQuestData);

        questData->SubscribeMsg(obj, pszName, type);
        SafeRelease(questData);
        return TRUE;
    }

    // Dromed.exe 0x004CC680: always TRUE.
    virtual BOOL UnsubscribeMsg(object obj, const char *pszName)
    {
        IQuestData *questData = AppGetObj(IQuestData);

        questData->UnsubscribeMsg(obj, pszName);
        SafeRelease(questData);
        return TRUE;
    }

    // Dromed.exe 0x004CC6E0: a new variable is made of the type given.
    virtual HRESULT Set(const char *pszName, int value, int type)
    {
        IQuestData *questData = AppGetObj(IQuestData);

        if (questData->Exists(pszName))
            questData->Set(pszName, value);
        else
            questData->Create(pszName, value, type);
        SafeRelease(questData);
        return S_OK;
    }

    // Dromed.exe 0x004CC6B0
    virtual int Get(const char *pszName)
    {
        IQuestData *questData = AppGetObj(IQuestData);
        int value = questData->Get(pszName);

        SafeRelease(questData);
        return value;
    }

    // Dromed.exe 0x004CC730
    virtual BOOL Exists(const char *pszName)
    {
        IQuestData *questData = AppGetObj(IQuestData);
        BOOL exists = questData->Exists(pszName);

        SafeRelease(questData);
        return exists;
    }
};

static cQuestSrv g_QuestSrvScriptService;
static sScrSrvRegData g_QuestSrvScrSrvRegData(&g_QuestSrvScriptService, &IID_IQuestScriptService);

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
