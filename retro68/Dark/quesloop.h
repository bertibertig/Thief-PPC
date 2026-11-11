// Thief PPC: src\engfeat\quesloop.h: the quest database's blocks and its
// loop client.
#ifndef QUESLOOP_H
#define QUESLOOP_H

#include "looptype.h"
#include "questapi.h"
#include "tagfile.h"

void QuestDataLoadTagFile(eQuestDataType type, ITagFile *file);
void QuestDataSaveTagFile(eQuestDataType type, ITagFile *file);

DECLARE_LG_GUID(LOOPID_Quest);
extern const sLoopClientDesc QuestDataLoopClientDesc;

#endif
