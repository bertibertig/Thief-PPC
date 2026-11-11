// Thief PPC: src\engfeat\questapi.h: the quest database, named integers
// the missions and scripts share (goal states, the difficulty, map
// pages). An entry belongs to the mission or the campaign; objects
// subscribe to an entry and get a "QuestChange" script message when it
// changes. Slot order of 1.37 (IQuestData 0x0C..0x44; 1.37 has no
// Filter slot and no network messages).
#ifndef QUESTAPI_H
#define QUESTAPI_H

#include "comtools.h"
#include "objtype.h"

DECLARE_LG_GUID(IID_IQuestData);
DECLARE_LG_GUID(IID_IQuestDataIter);

typedef int eQuestDataType;
enum {
    kQuestDataMission = 0,
    kQuestDataCampaign = 1,
    kQuestDataUnknown = 2 // saved with the mission
};

// Reads or writes nelem elements of elsize bytes; returns the bytes moved.
typedef long (*QuestMoveFunc)(void *buf, size_t elsize, size_t nelem);

struct IQuestDataIter : public IUnknown {
    virtual int Done() = 0;
    virtual HRESULT Next() = 0;
    virtual const char *Name() = 0;
    virtual int Value() = 0;
};

struct IQuestData : public IUnknown {
    virtual HRESULT Create(const char *name, int value, eQuestDataType type) = 0;
    // An entry that does not exist yet is made a campaign entry.
    virtual HRESULT Set(const char *name, int value) = 0;
    virtual int Get(const char *name) = 0;
    virtual int Exists(const char *name) = 0;
    virtual HRESULT Delete(const char *name) = 0;
    virtual IQuestDataIter *Iter(eQuestDataType type) = 0;
    virtual HRESULT DeleteAll() = 0;
    virtual HRESULT DeleteAllType(eQuestDataType type) = 0;
    virtual int Save(QuestMoveFunc move, eQuestDataType type) = 0;
    virtual int Load(QuestMoveFunc move, eQuestDataType type) = 0;
    virtual HRESULT SubscribeMsg(ObjID obj, const char *name, eQuestDataType type) = 0;
    virtual HRESULT UnsubscribeMsg(ObjID obj, const char *name) = 0;
    virtual HRESULT ObjDeleteListener(ObjID obj) = 0;
    virtual HRESULT UnsubscribeAll() = 0;
    virtual HRESULT ObjSpewListen(ObjID obj) = 0;
};

void QuestDataCreate();

// The script message an entry's subscribers get (sQuestMsg, "QuestChange"
// to obj with the entry's name and old and new value). Port: the script
// manager (IScriptMan::SendMessage) follows with critical-path step 3;
// until then this goes to the stand-in in UnportedSim.cpp.
void QuestSendChangeMsg(ObjID obj, const char *name, int oldValue, int newValue);

#endif
