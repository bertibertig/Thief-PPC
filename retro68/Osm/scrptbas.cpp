// Thief PPC: r:\prj\campatch\scripts\rel_h\scrptbas.h's code (see
// scrptbas.h), as compiled into miss01.osm.

#include "scrptbas.h"

#include "datascrs.h"
#include "drscrpt.h"
#include "engscrpt.h"
#include "hashfns.h"
#include "hashpp.h"
#include "hashset.h"
#include "linkscpt.h"
#include "lockscpt.h"
#include "objscrpt.h"
#include "phscrpt.h"
#include "propscpt.h"
#include "quesscpt.h"
#include "thief_platform.h"

IScriptMan *g_pOsmScriptMan;
tScriptPrintFunc g_pOsmPrint;

IObjectScriptService *g_pObjectSrv;
ILinkScriptService *g_pLinkSrv;
ILinkToolsScriptService *g_pLinkToolsSrv;
IDataScriptService *g_pDataSrv;
IQuestScriptService *g_pQuestSrv;
IDebugScriptService *g_pDebugSrv;
IPropertyScriptService *g_pPropertySrv;
IDoorScriptService *g_pDoorSrv;
ILockedScriptService *g_pLockedSrv;
IPhysSrv *g_pPhysSrv;

// miss01.osm 0x100475E0 (link::To)
object ScrLinkTo(const linkref &l)
{
    sLink link;

    g_pLinkToolsSrv->LinkGet(l, link);
    return object(link.dest);
}

// miss01.osm 0x10049B20 (link::GetData)
cMultiParm ScrLinkGetData(const linkref &l, const char *pszField)
{
    return g_pLinkToolsSrv->LinkGetData(l, pszField);
}

// ---------------------------------------------------------------------
// The message map (cScript::gm_MsgMap) and the classes that have theirs
// (cScript::gm_Mapped).

struct sScrMsgMapKey {
    const char *pszClass;
    const char *pszMessage;
};

// 0x0C bytes in 1.37: the key, then the router. The port adds a flag for
// the debug log of each entry's first use.
struct sScrMsgMapEntry {
    sScrMsgMapKey key;
    tScrMsgRouter router;
#ifdef THIEF_DEBUG_BUILD
    int logged;
#endif
};

// miss01.osm 0x1002B090 (Hash), 0x1002B030 (IsEqual): the class with
// case, the message without.
struct cScrMsgMapHash {
    static uint Hash(const sScrMsgMapKey *key) { return HashStringCaseless(key->pszMessage) ^ HashString(key->pszClass); }
    static BOOL IsEqual(const sScrMsgMapKey *a, const sScrMsgMapKey *b)
    {
        return strcmp(a->pszClass, b->pszClass) == 0 && _stricmp(a->pszMessage, b->pszMessage) == 0;
    }
};

class cScrMsgMap : public cHashSet<sScrMsgMapEntry *, const sScrMsgMapKey *, cScrMsgMapHash> {
protected:
    virtual tHashSetKey GetKey(tHashSetNode node) const { return (tHashSetKey)&((sScrMsgMapEntry *)node)->key; }
};

class cScrMappedClasses : public cHashSet<char *, const char *, cStringHashFunctions> {
protected:
    virtual tHashSetKey GetKey(tHashSetNode node) const { return (tHashSetKey)node; }
};

// Made at the first use and never destroyed: the engine's shutdown (run
// from the exit handlers) still sends scripts messages after the
// program's statics are gone.
static cScrMsgMap &MsgMap()
{
    static cScrMsgMap *s_pMap = new cScrMsgMap;

    return *s_pMap;
}

static cScrMappedClasses &MappedClasses()
{
    static cScrMappedClasses *s_pMapped = new cScrMappedClasses;

    return *s_pMapped;
}

static char *StrDup(const char *s)
{
    char *p = (char *)malloc(strlen(s) + 1);

    strcpy(p, s);
    return p;
}

// ---------------------------------------------------------------------
// cScript

cScript::cScript(const char *, ObjID iHostObjId) : self(iHostObjId), m_time(0), m_nRefs(1) {}

cScript::~cScript() {}

HRESULT cScript::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IScript) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

ULONG cScript::AddRef()
{
    return ++m_nRefs;
}

ULONG cScript::Release()
{
    ULONG refs = --m_nRefs;

    if (refs == 0)
        OnFinalRelease();
    return refs;
}

void cScript::OnFinalRelease()
{
    delete this;
}

void cScript::Init()
{
    const char *name = GetClassName();

    if (MappedClasses().Search(name) == NULL) {
        DoAddMsgMaps();
        MappedClasses().Insert(StrDup(name));
    }
}

void cScript::AddMsgMapEntry(const char *pszMessage, tScrMsgRouter router)
{
    sScrMsgMapKey key;
    sScrMsgMapEntry *entry;

    key.pszClass = GetClassName();
    key.pszMessage = pszMessage;
    entry = MsgMap().Search(&key);
    if (entry == NULL) {
        entry = new sScrMsgMapEntry;
        entry->key.pszClass = GetClassName();
        entry->key.pszMessage = StrDup(pszMessage);
#ifdef THIEF_DEBUG_BUILD
        entry->logged = 0;
#endif
        MsgMap().Insert(entry);
    }
    entry->router = router;
}

// The message's time kept, the trace's print (a break point prints only:
// the port has no debugger break), then the router or OnMessage_.
// Always S_OK.
HRESULT cScript::ReceiveMessage(sScrMsg *pMsg, sMultiParm *pReply, eScrTraceAction debugAction)
{
    sScrMsgMapKey key;
    sScrMsgMapEntry *entry;
    cMultiParm *reply = static_cast<cMultiParm *>(pReply);

    key.pszClass = GetClassName();
    key.pszMessage = pMsg->message;
    entry = MsgMap().Search(&key);
    m_time = pMsg->time;
    if (debugAction == kBreak && g_pOsmPrint != NULL)
        g_pOsmPrint("Breaking: script %s on object %d getting %s.\n", GetClassName(), pMsg->to, pMsg->message);
    else if (debugAction == kSpew && g_pOsmPrint != NULL)
        g_pOsmPrint("Script %s on object %d getting %s.\n", GetClassName(), pMsg->to, pMsg->message);
    if (entry == NULL) {
        OnMessage_(*pMsg, reply);
    } else {
#ifdef THIEF_DEBUG_BUILD
        if (!entry->logged) {
            entry->logged = 1;
            ThiefLog("osm: %s gets its first %s (object %d)", GetClassName(), pMsg->message, pMsg->to);
        }
#endif
        (this->*entry->router)(pMsg, reply);
    }
    return S_OK;
}

// miss01.osm 0x10005780
cMultiParm cScript::GetData(const char *pszName)
{
    sScrDatumTag tag;
    cMultiParm value;

    tag.objId = self;
    tag.pszClass = GetClassName();
    tag.pszName = pszName;
    g_pOsmScriptMan->GetScriptData(&tag, &value);
    return value;
}

// miss01.osm 0x10004EC0
void cScript::SetData(const char *pszName, const cMultiParm &value)
{
    sScrDatumTag tag;

    tag.objId = self;
    tag.pszClass = GetClassName();
    tag.pszName = pszName;
    g_pOsmScriptMan->SetScriptData(&tag, &value);
}

// miss01.osm 0x10004E20
BOOL cScript::IsDataSet(const char *pszName)
{
    sScrDatumTag tag;

    tag.objId = self;
    tag.pszClass = GetClassName();
    tag.pszName = pszName;
    return g_pOsmScriptMan->IsScriptDataSet(&tag);
}

// miss01.osm 0x10005E60: the value it had.
cMultiParm cScript::ClearData(const char *pszName)
{
    sScrDatumTag tag;
    cMultiParm value;

    tag.objId = self;
    tag.pszClass = GetClassName();
    tag.pszName = pszName;
    g_pOsmScriptMan->ClearScriptData(&tag, &value);
    return value;
}

// miss01.osm 0x10005140: in milliseconds (time × 1000, truncated).
tScrTimer cScript::SetOneShotTimer(ObjID to, const char *pszName, float time, const cMultiParm &data)
{
    return g_pOsmScriptMan->SetTimedMessage2(to, pszName, (ulong)(long)(time * 1000.0f), kSTM_OneShot, data);
}

// miss01.osm 0x1000C350
void cScript::KillTimer(tScrTimer timer)
{
    g_pOsmScriptMan->KillTimedMessage(timer);
}

// miss01.osm 0x10002330, 0x10002350, 0x10002370, 0x10002390: nothing.
void cScript::OnMessage_(sScrMsg &, cMultiParm *) {}
void cScript::OnBeginScript_(sScrMsg &, cMultiParm *) {}
void cScript::OnEndScript_(sScrMsg &, cMultiParm *) {}
void cScript::OnTimer_(sScrTimerMsg &, cMultiParm *) {}

// miss01.osm 0x100023B0
void cScript::DoAddMsgMaps()
{
    AddMsgMapEntry("BeginScript", SCRIPT_ROUTER(&cScript::RouteBeginScript));
    AddMsgMapEntry("EndScript", SCRIPT_ROUTER(&cScript::RouteEndScript));
    AddMsgMapEntry("Timer", SCRIPT_ROUTER(&cScript::RouteTimer));
}

// miss01.osm 0x10002490, 0x100024C0, 0x100024F0
void cScript::RouteBeginScript(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnBeginScript_(*pMsg, pReply);
}

void cScript::RouteEndScript(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnEndScript_(*pMsg, pReply);
}

void cScript::RouteTimer(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnTimer_(*static_cast<sScrTimerMsg *>(pMsg), pReply);
}

void cScript::PostMessage(ObjID to, const char *pszMessage, const cMultiParm &data, const cMultiParm &data2,
                          const cMultiParm &data3)
{
    g_pOsmScriptMan->PostMessage2(self, to, pszMessage, data, data2, data3);
}

cMultiParm cScript::SendMessage(ObjID to, const char *pszMessage, const cMultiParm &data, const cMultiParm &data2,
                                const cMultiParm &data3)
{
    return g_pOsmScriptMan->SendMessage2(self, to, pszMessage, data, data2, data3);
}

// ---------------------------------------------------------------------
// The module's services: taken with the first module, released with the
// last.

static uint s_nModulesLoaded;

template <class I>
static void GetSrv(I *&pSrv, const GUID *pGuid)
{
    pSrv = (I *)g_pOsmScriptMan->GetService(pGuid);
}

static void AcquireServices()
{
    GetSrv(g_pObjectSrv, &IID_IObjectScriptService);
    GetSrv(g_pLinkSrv, &IID_ILinkScriptService);
    GetSrv(g_pLinkToolsSrv, &IID_ILinkToolsScriptService);
    GetSrv(g_pDataSrv, &IID_IDataScriptService);
    GetSrv(g_pQuestSrv, &IID_IQuestScriptService);
    GetSrv(g_pDebugSrv, &IID_IDebugScriptService);
    GetSrv(g_pPropertySrv, &IID_IPropertyScriptService);
    GetSrv(g_pDoorSrv, &IID_IDoorScriptService);
    GetSrv(g_pLockedSrv, &IID_ILockedScriptService);
    GetSrv(g_pPhysSrv, &IID_IPhysSrv);
}

static void ReleaseServices()
{
    SafeRelease(g_pObjectSrv);
    SafeRelease(g_pLinkSrv);
    SafeRelease(g_pLinkToolsSrv);
    SafeRelease(g_pDataSrv);
    SafeRelease(g_pQuestSrv);
    SafeRelease(g_pDebugSrv);
    SafeRelease(g_pPropertySrv);
    SafeRelease(g_pDoorSrv);
    SafeRelease(g_pLockedSrv);
    SafeRelease(g_pPhysSrv);
}

// ---------------------------------------------------------------------
// cScriptModule

cScriptModule::cScriptModule(const sScrClassInstall *pClasses, uint nClasses)
    : m_pClasses(pClasses), m_nClasses(nClasses), m_nRefs(0)
{
    m_szName[0] = 0;
}

HRESULT cScriptModule::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IScriptModule) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

ULONG cScriptModule::AddRef()
{
    return ++m_nRefs;
}

// A static object, never deleted; the last reference stands for the
// DLL's unload.
ULONG cScriptModule::Release()
{
    if (m_nRefs == 0)
        return 0;
    if (--m_nRefs == 0 && s_nModulesLoaded > 0 && --s_nModulesLoaded == 0)
        ReleaseServices();
    return m_nRefs;
}

const char *cScriptModule::GetName()
{
    return m_szName;
}

const sScrClassDesc *cScriptModule::GetFirstClass(tScrIter *pIter)
{
    if (m_Classes.Size() == 0)
        return NULL;
    *pIter = (tScrIter)0;
    return &m_Classes[0];
}

const sScrClassDesc *cScriptModule::GetNextClass(tScrIter *pIter)
{
    uint index = (uint)(unsigned long)*pIter + 1;

    *pIter = (tScrIter)(unsigned long)index;
    return index < m_Classes.Size() ? &m_Classes[index] : NULL;
}

void cScriptModule::EndClassIter(tScrIter *) {}

void cScriptModule::SetName(const char *pszName)
{
    strncpy(m_szName, pszName, kScrMaxModuleName);
    m_szName[kScrMaxModuleName] = 0;
}

// 1.37 adds the classes in the DLL's static constructors
// (cScriptModule::AddClass, miss01.osm 0x100033F0: the module's name
// buffer, the class, its base, its factory); the port adds them from the
// module's table at its first load.
BOOL cScriptModule::ModuleInit(const char *pszName, IScriptMan *pScriptMan, tScriptPrintFunc pPrintFunc,
                               IScriptModule **ppModule)
{
    uint i;

    g_pOsmScriptMan = pScriptMan;
    g_pOsmPrint = pPrintFunc;
    if (m_nRefs == 0) {
        if (s_nModulesLoaded++ == 0)
            AcquireServices();
        m_nRefs = 1;
    } else {
        AddRef();
    }
    if (m_Classes.Size() == 0) {
        for (i = 0; i < m_nClasses; ++i) {
            sScrClassDesc desc;

            desc.pszModule = m_szName;
            desc.pszClass = m_pClasses[i].pszClass;
            desc.pszBaseClass = m_pClasses[i].pszBaseClass;
            desc.pfnFactory = m_pClasses[i].pfnFactory;
            m_Classes.Append(desc);
        }
    }
    SetName(pszName);
    *ppModule = this;
    return TRUE;
}
