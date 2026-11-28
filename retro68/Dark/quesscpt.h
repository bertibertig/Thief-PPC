// Thief PPC: src\script\quesscpt.h: the "QuestChange" script message
// (sQuestMsg) a quest variable's subscribers get from
// cQuestDataNode::SendMsgs (quest.cpp), and the quest script service
// (IQuestScriptService, "Quest" in the script modules).
//
// 1.37's sQuestMsg is 0x44 bytes: the sScrMsg (0x38), the variable's
// name +0x38 (the entry's own string, not copied), the old value +0x3C,
// the new value +0x40. Its persistence (Dromed.exe 0x005CD060, shared
// with another message by identical code folding) writes the sScrMsg's
// fields and int version 1, but neither name nor values: a loaded
// QuestChange has none.
#ifndef QUESSCPT_H
#define QUESSCPT_H

#include "objscrt.h"
#include "scrptmsg.h"
#include "scrptsrv.h"

#define kQuestMsgVer 1

struct sQuestMsg : public sScrMsg {
    sQuestMsg() : m_pName(NULL), m_oldValue(0), m_newValue(0) {}
    sQuestMsg(ObjID objID, const char *pName, int oldValue, int newValue)
        : sScrMsg(objID, "QuestChange"), m_pName(pName), m_oldValue(oldValue), m_newValue(newValue)
    {
    }

    PERSIST_DECLARE_PERSISTENT();

    const char *m_pName;
    int m_oldValue;
    int m_newValue;
};

// Slot order of 1.37's cQuestSrv vtable (0x00685490): Init 0x0C, End
// 0x10, SubscribeMsg 0x14, UnsubscribeMsg 0x18, Set 0x1C, Get 0x20,
// Exists 0x24. LG's IID 0x152 (0x00685480). The type is the quest data's
// (0 mission, 1 campaign, 2 unknown).
DECLARE_LG_GUID(IID_IQuestScriptService);

struct IQuestScriptService : public IAutoScriptService {
    virtual BOOL SubscribeMsg(object obj, const char *pszName, int type) = 0;
    virtual BOOL UnsubscribeMsg(object obj, const char *pszName) = 0;
    virtual HRESULT Set(const char *pszName, int value, int type) = 0;
    virtual int Get(const char *pszName) = 0;
    virtual BOOL Exists(const char *pszName) = 0;
};

#endif
