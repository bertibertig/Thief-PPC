// Thief PPC: src\engfeat\questprp.h: quest variable properties. The
// value is a bit set; an object matches when the bit numbered by the
// quest variable's current value is set (the difficulty properties:
// DiffDestroy 4 matches on the third difficulty).
#ifndef QUESTPRP_H
#define QUESTPRP_H

#include "objquery.h"
#include "propface.h"

DECLARE_LG_GUID(IID_IQuestVarProperty);

typedef int eQVarMatch;
enum {
    kQVarNoMatch = 0, // the objects that do not match
    kQVarMatch = 1
};

struct IQuestVarProperty : public IIntProperty {
    virtual int Matches(ObjID obj) = 0;                              // 0x5C
    virtual IObjectQuery *QueryAllMatches(eQVarMatch match) = 0;     // 0x60
};

IQuestVarProperty *CreateQuestVarProperty(const char *qvar, const sPropertyDesc *desc, ePropertyImpl impl);

#endif
