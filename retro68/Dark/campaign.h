// Thief PPC: src\engfeat\campaign.h and cmpgnmsg.h: the campaign
// (campaign.cpp), the state that lives across the missions of one game
// (the campaign's file variables, the quest data's campaign part). An
// aggregate member (IID_ICampaign) that dispatches its messages to its
// listeners: New on a new game, Save and Load with a saved game.
#ifndef CAMPAIGN_H
#define CAMPAIGN_H

#include "comtools.h"
#include "dispbase.h"

DECLARE_LG_GUID(IID_ICampaign);

struct ITagFile;

// The messages (one bit each, the listeners' interests).
enum eCampaignMsg {
    kCampaignReset = 1 << 0,    // to an empty but valid campaign
    kCampaignLoad = 1 << 1,     // from a file
    kCampaignSave = 1 << 2,     // to a file
    kCampaignDefault = 1 << 3,  // the default campaign
    kCampaignPostLoad = 1 << 4, // after a load
    kCampaignAll = 0xFF
};

// What the listeners get (sDispatchMsg's kind, then more): the database
// message of the same meaning (dbasemsg.h) and the file.
struct sCampaignMsg {
    ulong kind;
    ulong db_kind;
    ITagFile *file;
};

// Slot order in Dromed.exe: the cDispatch slots, then 0x18 New,
// 0x1C Save, 0x20 Load.
struct ICampaign : public IUnknown {
    virtual HRESULT Listen(const sDispatchListenerDesc *desc) = 0;
    virtual HRESULT Unlisten(const GUID *id) = 0;
    virtual HRESULT SendMsg(const sDispatchMsg *msg) = 0;
    virtual HRESULT New() = 0;
    virtual HRESULT Save(ITagFile *file) = 0;
    virtual HRESULT Load(ITagFile *file) = 0;
};

void CampaignCreate(void); // Dromed.exe 0x00407B10

#endif
