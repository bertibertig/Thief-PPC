// Thief PPC: src\script\quesscpt.h (part): the "QuestChange" script
// message (sQuestMsg) a quest variable's subscribers get from
// cQuestDataNode::SendMsgs (quest.cpp). The quest script service
// (cQuestSrv) of the same module follows with critical-path step 3.3.
//
// 1.37's sQuestMsg is 0x44 bytes: the sScrMsg (0x38), the variable's
// name +0x38 (the entry's own string, not copied), the old value +0x3C,
// the new value +0x40. Its persistence (Dromed.exe 0x005CD060, shared
// with another message by identical code folding) writes the sScrMsg's
// fields and int version 1, but neither name nor values: a loaded
// QuestChange has none.
#ifndef QUESSCPT_H
#define QUESSCPT_H

#include "scrptmsg.h"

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

#endif
