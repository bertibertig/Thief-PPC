// Thief PPC: src\engfeat\questprp.cpp: quest variable properties, int
// properties that keep the name of a quest variable. Left out: the
// struct description "tQVarVal" for the editor (IStructDescTools).

#include "questprp.h"

#include <stdlib.h>
#include <string.h>

#include "appagg.h"
#include "dataops_.h"
#include "propert_.h"
#include "questapi.h"

DEFINE_LG_GUID(IID_IQuestVarProperty, 0x31D);

// Dromed.exe 0x007BC3A0
static cSimpleDataOps gQVarOps;

// The objects whose value has (or lacks) one bit, through the property's
// own iteration.
class cQuestObjQuery : public cBaseObjectQuery {
public:
    // Dromed.exe 0x0043E820 (made in cQVarProp::QueryAllMatches)
    cQuestObjQuery(IQuestVarProperty *prop, int bit, eQVarMatch match)
        : m_pProp(prop), m_Bit(1 << bit), m_bWant(match == kQVarMatch), m_Obj(OBJ_NULL)
    {
        m_pProp->AddRef();
        m_pProp->IterStart(&m_Iter);
        Scan();
    }
    // Dromed.exe 0x0043E970
    virtual ~cQuestObjQuery()
    {
        m_pProp->IterStop(&m_Iter);
        SafeRelease(m_pProp);
    }

    // Dromed.exe 0x0043E8F0
    virtual int Done() { return m_Obj == OBJ_NULL; }
    virtual ObjID Object() { return m_Obj; }
    // Dromed.exe 0x0043E910
    virtual HRESULT Next()
    {
        if (m_Obj != OBJ_NULL)
            Scan();
        return S_OK;
    }

private:
    void Scan()
    {
        int value;

        while (m_pProp->IterNextValue(&m_Iter, &m_Obj, &value)) {
            if (m_bWant == ((value & m_Bit) != 0))
                return;
        }
        m_Obj = OBJ_NULL;
    }

    IQuestVarProperty *m_pProp; // +0x08
    sPropertyObjIter m_Iter;    // +0x0C
    int m_Bit;                  // +0x20
    int m_bWant;                // +0x24
    ObjID m_Obj;                // +0x28
};

class cQVarProp : public cGenericProperty<IQuestVarProperty, &IID_IQuestVarProperty, int> {
    typedef cGenericProperty<IQuestVarProperty, &IID_IQuestVarProperty, int> cParent;

public:
    cQVarProp(const char *qvar, const sPropertyDesc *desc, IPropertyStore *store)
        : cParent(desc, store), m_pQVar(strdup(qvar)), m_pQuest(AppGetObj(IQuestData))
    {
    }
    // Dromed.exe 0x0043EB00
    virtual ~cQVarProp()
    {
        SafeRelease(m_pQuest);
        free(m_pQVar);
    }

    // Dromed.exe 0x0043EAA0
    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "tQVarVal", sizeof(int) };
        return &desc;
    }
    // Dromed.exe 0x0043EAB0
    virtual int Matches(ObjID obj)
    {
        int bit = m_pQuest->Get(m_pQVar), value = 0;

        Get(obj, &value);
        return (1 << bit) & value;
    }
    // Dromed.exe 0x0043E820
    virtual IObjectQuery *QueryAllMatches(eQVarMatch match)
    {
        return new cQuestObjQuery(this, m_pQuest->Get(m_pQVar), match);
    }

private:
    char *m_pQVar;         // +0xBC (cAnsiStr)
    IQuestData *m_pQuest;  // +0xC8
};

// Dromed.exe 0x0043E9E0
IQuestVarProperty *CreateQuestVarProperty(const char *qvar, const sPropertyDesc *desc, ePropertyImpl impl)
{
    IPropertyStore *store = CreateGenericPropertyStore(impl, NULL);
    cQVarProp *prop = new cQVarProp(qvar, desc, store);

    store->SetOps(&gQVarOps);
    SafeRelease(store);
    return prop;
}
