// Thief PPC: src\framewrk\filevar.cpp: file variables and their loop
// client. A variable reads and writes its block raw (1.37 has no
// per-variable read/write slots); the port swaps it through the
// description's layout. The campaign's variables go through the
// campaign (ICampaign, campaign.cpp: the client listens to it from the
// application's init message on).

#include "filevar.h"

#include <string.h>

#include "appagg.h"
#include "campaign.h"
#include "config.h"
#include "dataops_.h"
#include "dbasemsg.h"
#include "loopapi.h"
#include "win32.h"

DEFINE_LG_GUID(LOOPID_FileVar, 0x31A);

static cFileVarList *gpFileVars; // 0x007B2A00

// Dromed.exe 0x00413480
cFileVarList *cFileVarBase::AllFileVars()
{
    if (gpFileVars == NULL)
        gpFileVars = new cFileVarList;
    return gpFileVars;
}

// Dromed.exe 0x00413120
cFileVarBase::cFileVarBase() : m_pBlock(NULL), m_nSize(0), m_pDesc(NULL)
{
    AllFileVars()->Append(this);
}

// Dromed.exe 0x004131C0: the list goes when its last variable does.
cFileVarBase::~cFileVarBase()
{
    cFileVarList *list = AllFileVars();
    cFileVarList::cNode *node;

    for (node = list->GetFirst(); node != NULL; node = node->next) {
        if (node->item == this) {
            list->Delete(node);
            break;
        }
    }
    if (list->GetFirst() == NULL) {
        delete gpFileVars;
        gpFileVars = NULL;
    }
}

// Dromed.exe 0x00413300
void cFileVarBase::Reset()
{
    memset(m_pBlock, 0, m_nSize);
}

// Dromed.exe 0x00413320: the block open, if the variable belongs to the
// running game (config "game") and the file's version is not older than
// the last good one.
int cFileVarBase::SetupFile(ITagFile *file)
{
    char game[64];
    TagVersion version;

    if (m_pDesc->game != NULL) {
        memset(game, 0, sizeof(game));
        config_get_raw("game", game, sizeof(game));
        if (_strnicmp(game, m_pDesc->game, sizeof(game)) != 0)
            return FALSE;
    }
    version = m_pDesc->version;
    if (file->OpenBlock(&m_pDesc->tag, &version) < 0)
        return FALSE;
    if (VersionNumsCompare(&version, &m_pDesc->last_good_version) < 0) {
        file->CloseBlock();
        return FALSE;
    }
    return TRUE;
}

// Dromed.exe 0x004133D0
void cFileVarBase::CleanupFile(ITagFile *file)
{
    file->CloseBlock();
}

// Dromed.exe 0x004133E0
void cFileVarBase::DatabaseMsg(ulong msg, ITagFile *file)
{
    char *copy;

    switch (DB_MSG(msg)) {
    case kDatabaseReset:
        Reset();
        break;
    case kDatabaseLoad:
        if (SetupFile(file)) {
            file->Read((char *)m_pBlock, m_nSize);
            DataOpsSwapLE(m_pBlock, m_nSize, m_pDesc->layout);
            CleanupFile(file);
        }
        break;
    case kDatabaseSave:
        if (SetupFile(file)) {
            copy = new char[m_nSize];
            memcpy(copy, m_pBlock, m_nSize);
            DataOpsSwapLE(copy, m_nSize, m_pDesc->layout);
            file->Write(copy, m_nSize);
            delete[] copy;
            CleanupFile(file);
        }
        break;
    case kDatabaseDefault:
    case kDatabasePostLoad:
        Update();
        break;
    }
}

// Dromed.exe 0x00413580: the message to every variable of one file.
static void SendToFileVars(ulong msg, ITagFile *file, eWhichVarFile which)
{
    cFileVarList::cNode *node, *next;

    for (node = cFileVarBase::AllFileVars()->GetFirst(); node != NULL; node = next) {
        next = node->next;
        if (node->item->Desc()->file == which)
            node->item->DatabaseMsg(msg, file);
    }
}

// Dromed.exe 0x00413600: the campaign's message to its variables.
static void FileVarCampaignMsg(const sDispatchMsg *dispatchMsg, const sDispatchListenerDesc *desc)
{
    const sCampaignMsg *msg = (const sCampaignMsg *)dispatchMsg;

    SendToFileVars(msg->db_kind, msg->file, kCampaignVar);
}

// Dromed.exe 0x006A28B8
static const sDispatchListenerDesc FileVarCampaignListener = { &LOOPID_FileVar, kCampaignAll, FileVarCampaignMsg, NULL };

// Dromed.exe 0x00413620
static void FileVarCampaignInit(void)
{
    ICampaign *campaign = AppGetObj(ICampaign);

    campaign->Listen(&FileVarCampaignListener);
    SafeRelease(campaign);
}

// The application's init message (loopapp.h).
enum { kMsgAppInit = 0x200000 };

// A static singleton (cCTUnaggregated<ILoopClient, ..., 1>: never deleted).
class cFileVarClient : public ILoopClient {
public:
    cFileVarClient() : m_nRefs(1) { FileVarClientDesc.factory.pClient = this; }

    virtual HRESULT QueryInterface(REFIID id, void **ppObject)
    {
        if (IsEqualGUID(id, &IID_ILoopClient) || IsEqualGUID(id, &IID_IUnknown)) {
            *ppObject = this;
            AddRef();
            return S_OK;
        }
        *ppObject = NULL;
        return E_NOINTERFACE;
    }
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release() { return --m_nRefs; }

    virtual short GetVersion() { return 1; }
    // Dromed.exe 0x004134C0
    virtual const sLoopClientDesc *GetDescription() { return &FileVarClientDesc; }
    // Dromed.exe 0x00413510. A reset without partitions resets the
    // mission's and the game system's variables.
    virtual eLoopMessageResult ReceiveMessage(eLoopMessage message, tLoopMessageData data)
    {
        const sDatabaseMsg *db;
        ulong parts;

        if (message == kMsgDatabase) {
            db = (const sDatabaseMsg *)data;
            parts = db->msg;
            if (parts == 0)
                parts = kDBMission | kDBGameSys;
            if (parts & kDBMission)
                SendToFileVars(db->msg, db->file, kMissionVar);
            if (parts & kDBGameSys)
                SendToFileVars(db->msg, db->file, kGameSysVar);
        }
        if (message == kMsgAppInit)
            FileVarCampaignInit();
        return kLoopDispatchContinue;
    }

private:
    ulong m_nRefs;
};

static cFileVarClient gFileVarClient; // 0x007B29F8

// Dromed.exe 0x006A2860. The factory is the static client, set when the
// client is constructed (the union's first member is the callback).
sLoopClientDesc FileVarClientDesc = {
    &LOOPID_FileVar,
    "File Variable Client",
    0x1000,
    kMsgEnd | kMsgDatabase | kMsgAppInit,
    kLCF_Singleton
};
