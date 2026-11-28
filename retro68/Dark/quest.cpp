// Thief PPC: src\engfeat\quest.cpp: the quest database (IQuestData), an
// aggregate member after the object system.
//
// Entries are in a caseless string hash set (101 buckets); an entry is
// { name, value, type, the objects subscribed to it (newest first) and
// their count }. A second table maps each subscribed object to the
// entries it subscribed to, so its subscriptions go when it is deleted.
// Create and Set send a "QuestChange" message to every subscriber, also
// when the value stays the same.
//
// Port guards:
// - DeleteAll/DeleteAllType: 1.37 deletes the entry its iteration handle
//   stands on and then steps the handle from the freed chain link (the
//   pooled link survives in 1.37); the port steps first.
// - UnsubscribeMsg: 1.37 finds the entry in the object's list by a
//   case-sensitive name compare, the entry itself by a caseless one, so a
//   name in another case leaves a stale entry pointer in the object's
//   list; the port compares the entry.
// - Load: 1.37 takes any name length; the port fails above 1024 bytes
//   and ends the name with a NUL.

#include "questapi.h"

#include <stdlib.h>
#include <string.h>

#include "aggmemb.h"
#include "appagg.h"
#include "dlist.h"
#include "hashpp.h"
#include "hashset.h"
#include "iobjsys.h"
#include "quesscpt.h"
#include "scrptapi.h"
#include "thief_platform.h"

DEFINE_LG_GUID(IID_IQuestData, 0x31B);
DEFINE_LG_GUID(IID_IQuestDataIter, 0x31C);

class cQuestDataNode {
public:
    cQuestDataNode(const char *name, eQuestDataType type)
        : m_pName(strdup(name)), m_Value(0), m_Type(type), m_nSubscribers(0)
    {
    }
    ~cQuestDataNode() { free(m_pName); }

    HRESULT SendMsgs(int oldValue) const;

    char *m_pName;                          // +0x04 (cAnsiStr)
    int m_Value;                            // +0x10
    eQuestDataType m_Type;                  // +0x14
    cSimpleDList<ObjID> m_Subscribers;      // +0x18
    int m_nSubscribers;                     // +0x20
};

typedef cSimpleDList<cQuestDataNode *> cQuestNodeList;

class cQuestDataHash : public cHashSet<cQuestDataNode *, const char *, cCaselessStringHashFunctions> {
public:
    // Dromed.exe 0x0043DF10 (cStrIHashSet)
    cQuestDataHash() : cHashSet<cQuestDataNode *, const char *, cCaselessStringHashFunctions>(101) {}

protected:
    // Dromed.exe 0x0043DC60
    virtual tHashSetKey GetKey(tHashSetNode node) const { return (tHashSetKey)((cQuestDataNode *)node)->m_pName; }
};

typedef cHashTable<ObjID, cQuestNodeList *, cHashTableFunctions<ObjID> > cQuestSubscribeHash;

// Dromed.exe 0x0043CBC0: "QuestChange" (sQuestMsg) to each subscriber.
HRESULT cQuestDataNode::SendMsgs(int oldValue) const
{
    IScriptMan *scriptMan = AppGetObj(IScriptMan);
    cSimpleDList<ObjID>::cNode *node;

    for (node = m_Subscribers.GetFirst(); node != NULL; node = node->next) {
        sQuestMsg msg(node->item, m_pName, oldValue, m_Value);

        scriptMan->SendMessage(&msg, NULL);
    }
    SafeRelease(scriptMan);
    return S_OK;
}

class cQuestDataIter : public IQuestDataIter {
public:
    // Dromed.exe 0x0043DD40 (made in cQuestData::Iter)
    cQuestDataIter(const cQuestDataHash *hash, eQuestDataType type) : m_nRefs(1), m_pHash(hash), m_Type(type)
    {
        m_pNode = hash->GetFirst(m_Handle);
        Match();
    }
    virtual ~cQuestDataIter() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject)
    {
        if (IsEqualGUID(id, &IID_IQuestDataIter) || IsEqualGUID(id, &IID_IUnknown)) {
            *ppObject = this;
            AddRef();
            return S_OK;
        }
        *ppObject = NULL;
        return E_NOINTERFACE;
    }
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release()
    {
        if (--m_nRefs != 0)
            return m_nRefs;
        delete this;
        return 0;
    }

    // Dromed.exe 0x0043DDD0
    virtual int Done() { return m_pNode == NULL; }
    // Dromed.exe 0x0043DDF0
    virtual HRESULT Next()
    {
        if (m_pNode != NULL) {
            m_pNode = m_pHash->GetNext(m_Handle);
            Match();
        }
        return S_OK;
    }
    // Dromed.exe 0x0043DE40
    virtual const char *Name() { return m_pNode != NULL ? m_pNode->m_pName : NULL; }
    // Dromed.exe 0x0043DE60
    virtual int Value() { return m_pNode != NULL ? m_pNode->m_Value : 0; }

private:
    void Match()
    {
        while (m_pNode != NULL && m_pNode->m_Type != m_Type)
            m_pNode = m_pHash->GetNext(m_Handle);
    }

    ulong m_nRefs;                 // +0x04
    tHashSetHandle m_Handle;       // +0x08
    cQuestDataNode *m_pNode;       // +0x14
    const cQuestDataHash *m_pHash; // +0x18
    eQuestDataType m_Type;         // +0x1C
};

class cQuestData : public IQuestData {
public:
    cQuestData(IUnknown *outer);
    virtual ~cQuestData();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual HRESULT Create(const char *name, int value, eQuestDataType type);
    virtual HRESULT Set(const char *name, int value);
    virtual int Get(const char *name);
    virtual int Exists(const char *name);
    virtual HRESULT Delete(const char *name);
    virtual IQuestDataIter *Iter(eQuestDataType type);
    virtual HRESULT DeleteAll();
    virtual HRESULT DeleteAllType(eQuestDataType type);
    virtual int Save(QuestMoveFunc move, eQuestDataType type);
    virtual int Load(QuestMoveFunc move, eQuestDataType type);
    virtual HRESULT SubscribeMsg(ObjID obj, const char *name, eQuestDataType type);
    virtual HRESULT UnsubscribeMsg(ObjID obj, const char *name);
    virtual HRESULT ObjDeleteListener(ObjID obj);
    virtual HRESULT UnsubscribeAll();
    virtual HRESULT ObjSpewListen(ObjID obj);

private:
    HRESULT Init();
    HRESULT Term();
    static void ObjListener(ObjID obj, eObjNotifyMsg msg, void *data);

    static HRESULT ControlInit(void *quest) { return ((cQuestData *)quest)->Init(); }
    static HRESULT ControlEnd(void *quest) { return ((cQuestData *)quest)->Term(); }
    static HRESULT ControlRelease(void *quest)
    {
        delete (cQuestData *)quest;
        return S_OK;
    }

    IUnknown *m_pOuter;                     // +0x04
    tObjListenerHandle m_ListenerHandle;    // +0x10
    cQuestDataHash m_NameHash;              // +0x14
    cQuestSubscribeHash m_SubscriberHash;   // +0x28
};

// Dromed.exe 0x0043DB60 (QuestDataCreate builds it)
cQuestData::cQuestData(IUnknown *outer) : m_pOuter(outer), m_ListenerHandle(0)
{
    static const sRelativeConstraint constraints[] = {
        { kConstrainAfter, &IID_IObjectSystem },
        { kNullConstraint, NULL }
    };
    sAggAddInfo info;

    if (outer != NULL) {
        info.pID = &IID_IQuestData;
        info.pszName = "IID_IQuestData";
        info.pAggregated = this;
        info.pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, ControlInit, ControlEnd, NULL);
        info.controlPriority = 0x4000;
        info.pControlConstraints = constraints;
        AddToAggregate(outer, &info, 1);
        info.pControl->Release();
    }
}

// Dromed.exe 0x0043DEA0. The subscriber lists still in the table go with
// the entries' (End deleted the entries, which unsubscribes them).
cQuestData::~cQuestData()
{
    int handle;

    for (handle = m_SubscriberHash.IterFirst(); handle >= 0; handle = m_SubscriberHash.IterNext(handle))
        delete m_SubscriberHash.IterValue(handle);
}

// Dromed.exe 0x0043DC70
HRESULT cQuestData::Init()
{
    sObjListenerDesc desc = { ObjListener, NULL };
    IObjectSystem *objSys = AppGetObj(IObjectSystem);

    m_ListenerHandle = objSys->Listen(&desc);
    SafeRelease(objSys);
    return S_OK;
}

// Dromed.exe 0x0043DCC0
HRESULT cQuestData::Term()
{
    DeleteAll();
    return S_OK;
}

// Dromed.exe 0x0043CDB0
HRESULT cQuestData::Create(const char *name, int value, eQuestDataType type)
{
    cQuestDataNode *node = m_NameHash.Search(name);
    int oldValue;

    if (node != NULL) {
        oldValue = node->m_Value;
        node->m_Value = value;
        if (node->m_Type != type)
            node->m_Type = type;
    } else {
        node = new cQuestDataNode(name, type);
        node->m_Value = value;
        m_NameHash.Insert(node);
        oldValue = 0;
    }
    node->SendMsgs(oldValue);
    return S_OK;
}

// Dromed.exe 0x0043CE90
HRESULT cQuestData::Set(const char *name, int value)
{
    cQuestDataNode *node = m_NameHash.Search(name);
    int oldValue;

    if (node == NULL)
        return Create(name, value, kQuestDataCampaign);
    oldValue = node->m_Value;
    node->m_Value = value;
    node->SendMsgs(oldValue);
    return S_OK;
}

// Dromed.exe 0x0043CF20
int cQuestData::Get(const char *name)
{
    cQuestDataNode *node = m_NameHash.Search(name);

    return node != NULL ? node->m_Value : 0;
}

// Dromed.exe 0x0043DCD0
int cQuestData::Exists(const char *name)
{
    return m_NameHash.Search(name) != NULL;
}

// Dromed.exe 0x0043CF90: S_FALSE when obj is subscribed already. A new
// entry is made with the value 0.
HRESULT cQuestData::SubscribeMsg(ObjID obj, const char *name, eQuestDataType type)
{
    cQuestDataNode *node = m_NameHash.Search(name);
    cSimpleDList<ObjID>::cNode *sub;
    cQuestNodeList *list;

    if (node == NULL) {
        Create(name, 0, type);
        node = m_NameHash.Search(name);
    }
    for (sub = node->m_Subscribers.GetFirst(); sub != NULL; sub = sub->next) {
        if (sub->item == obj)
            return S_FALSE;
    }
    node->m_Subscribers.Prepend(obj);
    ++node->m_nSubscribers;
    if (!m_SubscriberHash.Lookup(obj, &list)) {
        list = new cQuestNodeList;
        m_SubscriberHash.Set(obj, list);
    }
    list->Append(node);
    return S_OK;
}

// Dromed.exe 0x0043D1F0
HRESULT cQuestData::UnsubscribeMsg(ObjID obj, const char *name)
{
    cQuestDataNode *node = m_NameHash.Search(name);
    cSimpleDList<ObjID>::cNode *sub;
    cQuestNodeList::cNode *entry;
    cQuestNodeList *list;

    if (node == NULL)
        return S_FALSE;
    for (sub = node->m_Subscribers.GetFirst(); sub != NULL; sub = sub->next) {
        if (sub->item == obj)
            break;
    }
    if (sub == NULL)
        return S_FALSE;
    node->m_Subscribers.Delete(sub);
    --node->m_nSubscribers;
    if (m_SubscriberHash.Lookup(obj, &list)) {
        for (entry = list->GetFirst(); entry != NULL; entry = entry->next) {
            if (entry->item == node) {
                list->Delete(entry);
                break;
            }
        }
        if (list->GetFirst() == NULL) {
            m_SubscriberHash.Delete(obj);
            delete list;
        }
    }
    return S_OK;
}

// Dromed.exe 0x0043D400
HRESULT cQuestData::UnsubscribeAll()
{
    tHashSetHandle handle;
    cQuestDataNode *node;
    int i;

    for (node = m_NameHash.GetFirst(handle); node != NULL; node = m_NameHash.GetNext(handle)) {
        node->m_Subscribers.DestroyAll();
        node->m_nSubscribers = 0;
    }
    for (i = m_SubscriberHash.IterFirst(); i >= 0; i = m_SubscriberHash.IterNext(i))
        delete m_SubscriberHash.IterValue(i);
    m_SubscriberHash.Clear(kHashDefaultSize);
    return S_OK;
}

// Dromed.exe 0x0043D590: the entry's subscribers are unsubscribed first.
HRESULT cQuestData::Delete(const char *name)
{
    cQuestDataNode *node = m_NameHash.Search(name);
    cSimpleDList<ObjID>::cNode *sub, *next;

    if (node == NULL)
        return S_FALSE;
    for (sub = node->m_Subscribers.GetFirst(); sub != NULL; sub = next) {
        next = sub->next;
        UnsubscribeMsg(sub->item, name);
    }
    m_NameHash.RemoveByKey(node->m_pName);
    delete node;
    return S_OK;
}

// Dromed.exe 0x0043D710
HRESULT cQuestData::DeleteAll()
{
    tHashSetHandle handle;
    cQuestDataNode *node;

    while ((node = m_NameHash.GetFirst(handle)) != NULL)
        Delete(node->m_pName);
    return S_OK;
}

// Dromed.exe 0x0043D760
HRESULT cQuestData::DeleteAllType(eQuestDataType type)
{
    tHashSetHandle handle;
    cQuestDataNode *node, *next;

    for (node = m_NameHash.GetFirst(handle); node != NULL; node = next) {
        next = m_NameHash.GetNext(handle);
        if (node->m_Type == type)
            Delete(node->m_pName);
    }
    return S_OK;
}

// Dromed.exe 0x0043DD40
IQuestDataIter *cQuestData::Iter(eQuestDataType type)
{
    return new cQuestDataIter(&m_NameHash, type);
}

// Dromed.exe 0x0043D7C0: per entry the name's length with its NUL (s32),
// the name and the value (s32). Unknown entries go with the mission.
int cQuestData::Save(QuestMoveFunc move, eQuestDataType type)
{
    tHashSetHandle handle;
    cQuestDataNode *node;
    int len;

    for (node = m_NameHash.GetFirst(handle); node != NULL; node = m_NameHash.GetNext(handle)) {
        if (node->m_Type == type || (node->m_Type == kQuestDataUnknown && type == kQuestDataMission)) {
            len = (int)strlen(node->m_pName) + 1;
            move(&len, sizeof(int), 1);
            move(node->m_pName, sizeof(char), len);
            move(&node->m_Value, sizeof(int), 1);
        }
    }
    return S_OK;
}

// Dromed.exe 0x0043D870: entries until the data ends; each is created
// with type.
int cQuestData::Load(QuestMoveFunc move, eQuestDataType type)
{
    char *name;
    int len, value;

    while (move(&len, sizeof(int), 1) == sizeof(int)) {
        if (len <= 0 || len > 1024)
            return E_FAIL;
        name = (char *)malloc(len);
        if (move(name, sizeof(char), len) != len || move(&value, sizeof(int), 1) != sizeof(int)) {
            free(name);
            return E_FAIL;
        }
        name[len - 1] = '\0';
        Create(name, value, type);
        free(name);
    }
    return S_OK;
}

// Dromed.exe 0x0043D950
void cQuestData::ObjListener(ObjID obj, eObjNotifyMsg msg, void *)
{
    IQuestData *quest = AppGetObj(IQuestData);

    if (msg == kObjNotifyDelete)
        quest->ObjDeleteListener(obj);
    SafeRelease(quest);
}

// Dromed.exe 0x0043D980: a deleted object's subscriptions.
HRESULT cQuestData::ObjDeleteListener(ObjID obj)
{
    cQuestNodeList *list;
    cQuestNodeList::cNode *entry;
    cSimpleDList<ObjID>::cNode *sub;
    cQuestDataNode *node;

    if (!m_SubscriberHash.Lookup(obj, &list))
        return S_OK;
    for (entry = list->GetFirst(); entry != NULL; entry = entry->next) {
        node = entry->item;
        for (sub = node->m_Subscribers.GetFirst(); sub != NULL; sub = sub->next) {
            if (sub->item == obj) {
                node->m_Subscribers.Delete(sub);
                --node->m_nSubscribers;
                break;
            }
        }
    }
    delete list;
    m_SubscriberHash.Delete(obj);
    return S_OK;
}

// Dromed.exe 0x0043DAC0: the entries obj subscribed to, to the monolog.
HRESULT cQuestData::ObjSpewListen(ObjID obj)
{
    cQuestNodeList *list;
    cQuestNodeList::cNode *entry;

    if (m_SubscriberHash.Lookup(obj, &list)) {
        for (entry = list->GetFirst(); entry != NULL; entry = entry->next)
            ThiefLog("quest: %d listens to %s (%d, type %d)", obj, entry->item->m_pName, entry->item->m_Value,
                     entry->item->m_Type);
    }
    return S_OK;
}

// Dromed.exe 0x0043DB60
void QuestDataCreate()
{
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);

    new cQuestData(outer);
    SafeRelease(outer);
}
