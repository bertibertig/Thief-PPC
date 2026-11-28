// Thief PPC: src\engfeat\quesloop.cpp: the quest database in the files
// and its loop client ("Quest Data System"). The mission's entries are
// block QUEST_DB, the campaign's QUEST_CMP (both version 0.1, which must
// match exactly). The campaign's go through the campaign client
// (ICampaign, registered on the application's init message; the editor's
// quest commands registered there are left out).
//
// Port: the entries' lengths and values are little-endian s32; the move
// function swaps every 4-byte element.

#include "quesloop.h"

#include <string.h>

#include "appagg.h"
#include "campaign.h"
#include "dbasemsg.h"
#include "loopapi.h"
#include "loopmsg.h"
#include "questapi.h"
#include "thief_platform.h"

DEFINE_LG_GUID(LOOPID_Quest, 0x31E);

static const TagFileTag kQuestSystemTags[] = { { "QUEST_DB" }, { "QUEST_CMP" } }; // 0x006ADD10
static const TagVersion kQuestSystemVersion = { 0, 1 };                          // 0x006ADD28

static ITagFile *gpQuestFile; // 0x007BC398

// Dromed.exe 0x0043E560
static long QuestMove(void *buf, size_t elsize, size_t nelem)
{
    long moved;
    size_t i;
    uchar *p = (uchar *)buf;

    if (elsize == 4 && gpQuestFile->OpenMode() == kTagOpenWrite) {
        for (i = 0; i < nelem; ++i)
            ThiefWriteLE32(p + i * 4, *(uint *)(p + i * 4));
        moved = gpQuestFile->Move((char *)buf, (int)(elsize * nelem));
        for (i = 0; i < nelem; ++i)
            *(uint *)(p + i * 4) = ThiefReadLE32(p + i * 4);
        return moved;
    }
    moved = gpQuestFile->Move((char *)buf, (int)(elsize * nelem));
    if (elsize == 4) {
        for (i = 0; i < nelem; ++i)
            *(uint *)(p + i * 4) = ThiefReadLE32(p + i * 4);
    }
    return moved;
}

// Dromed.exe 0x0043E580: TRUE when the block is open with exactly the
// expected version.
static int OpenQuestBlock(ITagFile *file, const TagFileTag *tag, const TagVersion *expected)
{
    TagVersion version = *expected;
    long result;

    gpQuestFile = file;
    result = file->OpenBlock(tag, &version);
    if (version.major == expected->major && version.minor == expected->minor)
        return result == 0;
    file->CloseBlock();
    return FALSE;
}

// Dromed.exe 0x0043E500
void QuestDataLoadTagFile(eQuestDataType type, ITagFile *file)
{
    IQuestData *quest;

    if (OpenQuestBlock(file, &kQuestSystemTags[type], &kQuestSystemVersion)) {
        quest = AppGetObj(IQuestData);
        quest->Load(QuestMove, type);
        file->CloseBlock();
        SafeRelease(quest);
    }
}

// Dromed.exe 0x0043E5F0
void QuestDataSaveTagFile(eQuestDataType type, ITagFile *file)
{
    IQuestData *quest;

    if (OpenQuestBlock(file, &kQuestSystemTags[type], &kQuestSystemVersion)) {
        quest = AppGetObj(IQuestData);
        quest->Save(QuestMove, type);
        file->CloseBlock();
        SafeRelease(quest);
    }
}

// Dromed.exe 0x0043E6D0: a reset drops the mission's entries and every
// subscription.
static void QuestDatabaseMsg(const sDatabaseMsg *msg)
{
    IQuestData *quest = AppGetObj(IQuestData);

    switch (DB_MSG(msg->msg)) {
    case kDatabaseReset:
        quest->DeleteAllType(kQuestDataMission);
        quest->UnsubscribeAll();
        break;
    case kDatabaseLoad:
        if (msg->msg & kDBMission)
            QuestDataLoadTagFile(kQuestDataMission, msg->file);
        break;
    case kDatabaseSave:
        if (msg->msg & kDBMission)
            QuestDataSaveTagFile(kQuestDataMission, msg->file);
        break;
    }
    SafeRelease(quest);
}

// Dromed.exe 0x0043E740: the campaign's part of the quest data.
static void QuestCampaignMsg(const sDispatchMsg *dispatchMsg, const sDispatchListenerDesc *desc)
{
    const sCampaignMsg *msg = (const sCampaignMsg *)dispatchMsg;
    IQuestData *quest = AppGetObj(IQuestData);

    switch (msg->kind) {
    case kCampaignReset:
        quest->DeleteAllType(kQuestDataCampaign);
        break;
    case kCampaignLoad:
        QuestDataLoadTagFile(kQuestDataCampaign, msg->file);
        break;
    case kCampaignSave:
        QuestDataSaveTagFile(kQuestDataCampaign, msg->file);
        break;
    }
    SafeRelease(quest);
}

// Dromed.exe 0x006ADD88
static const sDispatchListenerDesc QuestCampaignListener = { &LOOPID_Quest, kCampaignAll, QuestCampaignMsg, NULL };

// Dromed.exe 0x0043E7A0
static void QuestCampaignInit(void)
{
    ICampaign *campaign = AppGetObj(ICampaign);

    campaign->Listen(&QuestCampaignListener);
    SafeRelease(campaign);
}

// Dromed.exe 0x0043E680
static eLoopMessageResult QuestReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    switch (message) {
    case kMsgEnd:
        delete (tLoopClientData *)context;
        break;
    case kMsgDatabase:
        QuestDatabaseMsg((const sDatabaseMsg *)data);
        break;
    case kMsgAppInit:
        // Then QuestEditInit: the editor's quest commands, left out.
        QuestCampaignInit();
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x0043E650
static ILoopClient *QuestClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(QuestReceiveMessage, context, desc);
}

// Dromed.exe 0x006ADD30
const sLoopClientDesc QuestDataLoopClientDesc = {
    &LOOPID_Quest,
    "Quest Data System",
    0x4000,
    kMsgEnd | kMsgDatabase | 0x200000 | 0x400000,
    kLCF_Callback,
    { QuestClientFactory }
};
