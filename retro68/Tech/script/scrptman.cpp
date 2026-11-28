// Thief PPC: x:\prj\tech\libsrc\script\scrptman.cpp (Dromed.exe module
// scrptman.obj): the script manager (scrptman.h, scrptapi.h).
//
// Dispatch: a message goes to the scripts of its object in list order
// (the order of SetObjScripts' classes); a script setting kSMF_MsgBlock
// stops it there. To kScrObjIDAll (an object without scripts of that ID)
// it goes to every object in hash order. While a script handles a
// message its object is on the sending stack; SetObjScripts and ForgetObj
// for an object on the stack (ForgetAllObjs: any object) are deferred
// until the stack is empty. PumpMessages first sends the due timed
// messages (newest first; a one shot is killed before it is sent, a
// periodic one rescheduled from now), then the messages posted before the
// pump, in order.
//
// Port deviations: no .osm DLLs (scrptmod.cpp); no module data path
// lookup (the modules are linked in; SetModuleDatapath still keeps it);
// tracing keeps the API and the trace points, nothing reads them but
// FindDebugFlags (the editor's debugger is left out).

#include "scrptman.h"

#include <stdio.h>

#include "aggmemb.h"
#include "nullsrv.h"
#include "scrptsrv.h"

// LG's interface IDs (scrguid.h; Data1 0xCF at 0x0069A078 in 1.37).
DEFINE_LG_GUID(IID_IScriptMan, 0xCF);
DEFINE_LG_GUID(IID_IScript, 0xD0);
DEFINE_LG_GUID(IID_IScriptModule, 0xD4);

static const char kFile[] = "r:\\prj\\campatch\\libsrc\\script\\scrptman.cpp";

cScriptMan *g_pScriptMan;

cDynArray<sScrSrvRegData *> &ScrSrvRegData()
{
    static cDynArray<sScrSrvRegData *> s_Services;
    return s_Services;
}

// Dromed.exe 0x0062CD90
HRESULT _ScriptManCreate(REFIID, IScriptMan **, IUnknown *pOuter, tScrTimeFunc pfnTime, tScriptPrintFunc pfnPrint)
{
    if (pOuter != NULL) {
        g_pScriptMan = new cScriptMan(pOuter, pfnTime, pfnPrint);
        if (g_pScriptMan != NULL)
            return S_OK;
    }
    return E_FAIL;
}

void cScrServiceTable::DestroyAll()
{
    tHashSetHandle handle;
    sServiceTableEntry *entry, *next;

    for (entry = GetFirst(handle); entry != NULL; entry = next) {
        next = GetNext(handle);
        delete entry;
    }
    SetEmpty();
}

cScrTracePointHash::~cScrTracePointHash()
{
    tHashSetHandle handle;
    cScrTrace *trace, *next;

    for (trace = GetFirst(handle); trace != NULL; trace = next) {
        next = GetNext(handle);
        delete trace;
    }
    SetEmpty();
}

cScrTrace::cScrTrace(const char *pszMessage, ObjID hostObjID, eScrTraceAction traceAction, int iTraceLine)
    : m_HostObjID(hostObjID), m_TraceAction(traceAction), m_iTraceLine(iTraceLine)
{
    snprintf(m_Combo, sizeof(m_Combo), "%s:%d", pszMessage, hostObjID);
    if (iTraceLine < 0 || iTraceLine > 31)
        CriticalMsg(LogFmt("cScrTrace: iTraceLine out of range: %d\n", iTraceLine), kFile, 0xA6);
}

HRESULT sScrTimedMsg::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = (IUnknown *)this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

sScrDeferredAction::sScrDeferredAction(int a, ObjID o, const char **classes, uint n)
    : action(a), objId(o), ppszClasses(NULL), nClasses(n)
{
    uint i;

    if (n != 0) {
        ppszClasses = new const char *[n];
        for (i = 0; i < n; ++i)
            ppszClasses[i] = strcpy((char *)malloc(strlen(classes[i]) + 1), classes[i]);
    }
}

sScrDeferredAction::~sScrDeferredAction()
{
    uint i;

    if (nClasses != 0) {
        for (i = 0; i < nClasses; ++i)
            free((void *)ppszClasses[i]);
        delete[] ppszClasses;
    }
}

// Dromed.exe 0x0062CE60: joins the aggregate as IID_IScriptMan with its
// control at priority 0x1000; the trace line mask starts at 1, the timer
// IDs at 1, the data path empty.
cScriptMan::cScriptMan(IUnknown *outer, tScrTimeFunc pfnTime, tScriptPrintFunc pfnPrint)
    : m_pOuter(outer), m_fSendBeginMessages(FALSE), m_fFilterBeginMessages(FALSE), m_fInPump(FALSE),
      m_pfnTime(pfnTime), m_NextTimerID(1), m_pfnPrint(pfnPrint), m_iTraceLineMask(1)
{
    sAggAddInfo info;

    memset(&m_Datapath, 0, sizeof(m_Datapath));
    if (outer != NULL) {
        info.pID = &IID_IScriptMan;
        info.pszName = "IID_IScriptMan";
        info.pAggregated = this;
        info.pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, NULL, NULL, NULL);
        info.controlPriority = 0x1000;
        info.pControlConstraints = NULL;
        AddToAggregate(outer, &info, 1);
        info.pControl->Release();
    }
}

// Dromed.exe 0x0062D1F0: the members' destructors (the scripts' data and
// the trace points are deleted, the objects' tables only emptied).
cScriptMan::~cScriptMan()
{
    uint i;

    for (i = 0; i < m_DeferredActions.Size(); ++i)
        delete m_DeferredActions[i];
    if (g_pScriptMan == this)
        g_pScriptMan = NULL;
}

// Dromed.exe 0x0062D370: each registered service is exposed, Init'ed and
// Released (the manager holds it now).
HRESULT cScriptMan::GameInit()
{
    cDynArray<sScrSrvRegData *> &services = ScrSrvRegData();
    uint i;

    NullScriptServiceForceLink();
    for (i = 0; i < services.Size(); ++i) {
        ExposeService(services[i]->pService, services[i]->pGuid);
        services[i]->pService->Init();
        services[i]->pService->Release();
    }
    return S_OK;
}

// Dromed.exe 0x0062D470: End and Release each service, forget the
// services, the modules and the objects (their scripts are released by
// ClearModules' DisconnectAll).
HRESULT cScriptMan::GameEnd()
{
    cDynArray<sScrSrvRegData *> &services = ScrSrvRegData();
    uint i;

    for (i = 0; i < services.Size(); ++i) {
        services[i]->pService->End();
        services[i]->pService->Release();
    }
    m_Services.DestroyAll();
    ClearModules();
    m_ActiveObjs.DestroyAll();
    DatapathFree(&m_Datapath);
    return S_OK;
}

// Dromed.exe 0x0062D520
HRESULT cScriptMan::SetModuleDatapath(const Datapath *pDatapath)
{
    DatapathCopy(&m_Datapath, pDatapath);
    return S_OK;
}

// Dromed.exe 0x0062D540: the classes of all modules in module order; a
// class of a later module replaces one of the same name. The port ends
// the module's iteration (1.37 does not call EndClassIter).
void cScriptMan::LoadClasses()
{
    uint i;

    for (i = 0; i < m_Modules.Size(); ++i) {
        IScriptModule *module = m_Modules[i].pModule;
        tScrIter iter = NULL;
        const sScrClassDesc *desc;

        for (desc = module->GetFirstClass(&iter); desc != NULL; desc = module->GetNextClass(&iter)) {
            m_ClassDescs.RemoveByKey(desc->pszClass);
            m_ClassDescs.Insert((sScrClassDesc *)desc);
        }
        module->EndClassIter(&iter);
    }
}

// cFileSpec(name).SetFileExtension("osm").GetFileName(): the name without
// its directory, with the extension .osm.
static void ModuleFileName(const char *pszModule, char *buffer, uint size)
{
    const char *base = pszModule, *p;
    char *dot;

    for (p = pszModule; *p != 0; ++p) {
        if (*p == '\\' || *p == '/' || *p == ':')
            base = p + 1;
    }
    snprintf(buffer, size, "%s", base);
    dot = strrchr(buffer, '.');
    if (dot != NULL)
        *dot = 0;
    if (strlen(buffer) + 4 < size)
        strcat(buffer, ".osm");
}

// Dromed.exe 0x0062D680: a module of the same name is replaced. The
// objects' scripts are remade from the new set of classes; when the game
// is running, scripts that have not had their BeginScript get it.
HRESULT cScriptMan::AddModule(const char *pszModule)
{
    char fileName[kScrMaxModuleName + 1];
    sScrModuleInfo info;
    HRESULT result = S_OK;

    if (m_SendingTo.Size() != 0)
        CriticalMsg("Cannot add script modules from within a script", kFile, 0xA2);
    if (pszModule == NULL || *pszModule == 0)
        return E_FAIL;
    m_ActiveObjs.DisconnectAll();
    m_ClassDescs.SetEmpty();
    ModuleFileName(pszModule, fileName, sizeof(fileName));
    if (m_Modules.Remove(fileName, &info))
        FreeModule(&info);
    LoadModule(fileName, &info);
    if (info.pModule != NULL)
        m_Modules.Insert(info);
    else
        result = E_FAIL;
    LoadClasses();
    m_ActiveObjs.ConnectAll();
    DispatchBeginScripts();
    ExecuteDeferredActions();
    return result;
}

// Dromed.exe 0x0062D7F0: S_FALSE when no module has the name.
HRESULT cScriptMan::RemoveModule(const char *pszModule)
{
    char fileName[kScrMaxModuleName + 1];
    sScrModuleInfo info;

    if (m_SendingTo.Size() != 0)
        CriticalMsg("Cannot remove script modules from within a script", kFile, 0xDF);
    ModuleFileName(pszModule, fileName, sizeof(fileName));
    if (!m_Modules.Remove(fileName, &info))
        return S_FALSE;
    m_ActiveObjs.DisconnectAll();
    m_ClassDescs.SetEmpty();
    FreeModule(&info);
    LoadClasses();
    m_ActiveObjs.ConnectAll();
    return S_OK;
}

// Dromed.exe 0x0062D8B0
HRESULT cScriptMan::ClearModules()
{
    uint i;

    if (m_SendingTo.Size() != 0)
        CriticalMsg("Cannot remove script modules from within a script", kFile, 0xF8);
    m_ActiveObjs.DisconnectAll();
    m_ClassDescs.SetEmpty();
    for (i = 0; i < m_Modules.Size(); ++i)
        FreeModule(&m_Modules[i]);
    m_Modules.SetSize(0);
    return S_OK;
}

// Dromed.exe 0x0062D970
HRESULT cScriptMan::ExposeService(IUnknown *pService, const GUID *pGuid)
{
    sServiceTableEntry *entry;

    if (m_Services.Search(pGuid) != NULL)
        CriticalMsg("Duplicate service provided to script manager", kFile, 0x10A);
    entry = new sServiceTableEntry;
    entry->pService = pService;
    entry->pGuid = pGuid;
    m_Services.Insert(entry);
    pService->AddRef();
    return S_OK;
}

// Dromed.exe 0x0062DA10: AddRef'd; a service nobody exposed is the null
// service (NULL only when that is missing too).
IUnknown *cScriptMan::GetService(const GUID *pGuid)
{
    sServiceTableEntry *entry = m_Services.Search(pGuid);

    if (entry != NULL) {
        entry->pService->AddRef();
        return entry->pService;
    }
    if (!IsEqualGUID(pGuid, &IID_INullScriptService))
        return GetService(&IID_INullScriptService);
    return NULL;
}

// Dromed.exe 0x0062DAB0: the iterator is a new hash set handle.
const sScrClassDesc *cScriptMan::GetFirstClass(tScrIter *pIter)
{
    tHashSetHandle *handle = new tHashSetHandle;

    *pIter = (tScrIter)handle;
    return m_ClassDescs.GetFirst(*handle);
}

// Dromed.exe 0x0062DAE0
const sScrClassDesc *cScriptMan::GetNextClass(tScrIter *pIter)
{
    return m_ClassDescs.GetNext(*(tHashSetHandle *)*pIter);
}

// Dromed.exe 0x0062F7F0 (shared with EndTraceIter)
void cScriptMan::EndClassIter(tScrIter *pIter)
{
    delete (tHashSetHandle *)*pIter;
    *pIter = NULL;
}

// Dromed.exe 0x0062DB00
const sScrClassDesc *cScriptMan::GetClass(const char *pszClass)
{
    return m_ClassDescs.Search(pszClass);
}

BOOL cScriptMan::IsSendingTo(ObjID objId)
{
    uint i;

    for (i = 0; i < m_SendingTo.Size(); ++i) {
        if (m_SendingTo[i] == objId)
            return TRUE;
    }
    return FALSE;
}

// The BeginScripts that are due when the game runs: all objects', or
// after a load only the filter's (AddModule, SetObjScripts).
void cScriptMan::DispatchBeginScripts()
{
    if (!m_fSendBeginMessages)
        return;
    if (m_fFilterBeginMessages)
        m_ActiveObjs.DispatchBeginScriptsFiltered(&m_NeedBeginMessage);
    else
        m_ActiveObjs.DispatchBeginScriptsAll();
}

// Dromed.exe 0x0062DB70: the object's scripts are replaced by the classes
// given (in that order). A class it had before keeps its flags (so no
// second BeginScript); the scripts of classes it loses get EndScript
// (when the game runs) and lose their data. The result is Connect's:
// S_FALSE when a class is not loaded.
HRESULT cScriptMan::SetObjScripts(ObjID objId, const char **ppszClasses, uint n)
{
    cScrObj *obj, *oldObj;
    cScrScriptInfo *info, *oldInfo;
    HRESULT result;
    sScrMsg *msg;

    if (m_SendingTo.Size() != 0 && IsSendingTo(objId)) {
        DeferAction(kSDA_SetObjScripts, objId, ppszClasses, n);
        return S_OK;
    }
    oldObj = m_ActiveObjs.Search(objId);
    if (oldObj != NULL)
        m_ActiveObjs.RemoveObj(oldObj);
    obj = m_ActiveObjs.Insert(new cScrObj(objId));
    while (n != 0) {
        --n;
        obj->Prepend(new cScrScriptInfo(ppszClasses[n]));
    }
    result = obj->Connect();
    if (oldObj != NULL) {
        for (info = obj->GetFirst(); info != NULL; info = info->pNext) {
            oldInfo = oldObj->Search(info->className);
            if (oldInfo != NULL)
                info->flags = oldInfo->flags;
        }
    }
    DispatchBeginScripts();
    msg = new sScrMsg(objId, "EndScript");
    msg->time = GetTime();
    if (oldObj != NULL) {
        for (oldInfo = oldObj->GetFirst(); oldInfo != NULL; oldInfo = oldInfo->pNext) {
            if (oldInfo->pScript == NULL || obj->Search(oldInfo->className) != NULL)
                continue;
            if (m_fSendBeginMessages)
                DoSendDirect(oldInfo->pScript, msg, NULL);
            ClearScriptData(objId, oldInfo->className);
        }
        oldObj->Disconnect();
        delete oldObj;
    }
    msg->Release();
    ExecuteDeferredActions();
    return obj != NULL ? result : E_FAIL;
}

void cScriptMan::ReleaseTimedMsg(uint index)
{
    uint last = m_TimedMsgs.Size() - 1;

    m_TimedMsgs[index]->pMsg->Release();
    m_TimedMsgs[index]->Release();
    if (index != last)
        m_TimedMsgs[index] = m_TimedMsgs[last];
    m_TimedMsgs.SetSize(last);
}

// Dromed.exe 0x0062DF60: EndScript (when the game runs), the object's
// timed messages (from the last), its posted messages, its data, then
// the object. 1.37 walks the posted messages forward and steps past the
// one after each it deletes; the port does the same.
HRESULT cScriptMan::DoForgetObj(cScrObj *obj)
{
    ObjID objId;
    uint i;
    int t;

    if (obj == NULL)
        return S_FALSE;
    objId = obj->GetObjID();
    if (m_fSendBeginMessages) {
        sScrMsg *msg = new sScrMsg(objId, "EndScript");

        msg->time = GetTime();
        DoSendMessage(obj, msg, NULL);
        msg->Release();
    }
    for (t = (int)m_TimedMsgs.Size() - 1; t >= 0; --t) {
        if (m_TimedMsgs[t]->pMsg->to == objId)
            ReleaseTimedMsg((uint)t);
    }
    for (i = 0; i < m_PostedMsgs.Size(); ++i) {
        if (m_PostedMsgs[i]->to == objId) {
            m_PostedMsgs[i]->Release();
            m_PostedMsgs.DeleteItem(i);
        }
    }
    ClearScriptData(objId, NULL);
    obj->Disconnect();
    m_ActiveObjs.RemoveObj(obj);
    delete obj;
    ExecuteDeferredActions();
    return S_OK;
}

// Dromed.exe 0x0062E2C0
HRESULT cScriptMan::ForgetObj(ObjID objId)
{
    if (m_SendingTo.Size() != 0 && IsSendingTo(objId)) {
        DeferAction(kSDA_ForgetObj, objId, NULL, 0);
        return S_OK;
    }
    return DoForgetObj(m_ActiveObjs.Search(objId));
}

// Dromed.exe 0x0062E390: S_FALSE when already running.
HRESULT cScriptMan::BeginScripts()
{
    if (m_fSendBeginMessages)
        return S_FALSE;
    m_fSendBeginMessages = TRUE;
    m_ActiveObjs.DispatchBeginScriptsAll();
    return S_OK;
}

// Dromed.exe 0x0062E3C0
HRESULT cScriptMan::EndScripts()
{
    if (!m_fSendBeginMessages)
        return S_FALSE;
    m_fSendBeginMessages = FALSE;
    m_ActiveObjs.DispatchEndScriptsAll();
    return S_OK;
}

// Dromed.exe 0x0062E3F0: forgets every object (in hash order); messages
// and data of objects without scripts stay. The timer IDs restart at 1.
HRESULT cScriptMan::ForgetAllObjs()
{
    tHashSetHandle handle;
    cScrObj *obj;

    if (m_SendingTo.Size() != 0) {
        DeferAction(kSDA_ForgetObj, kScrObjIDAll, NULL, 0);
        return S_OK;
    }
    while ((obj = m_ActiveObjs.GetFirst(handle)) != NULL)
        DoForgetObj(obj);
    m_NextTimerID = 1;
    return S_OK;
}

// Dromed.exe 0x0062E470: any object with scripts (the message is not
// looked at).
BOOL cScriptMan::WantsMessage(ObjID objId, const char *)
{
    return m_ActiveObjs.Search(objId) != NULL;
}

HRESULT cScriptMan::DoSendDirect(IScript *script, sScrMsg *pMsg, sMultiParm *pReply)
{
    HRESULT result;

    m_SendingTo.Append(pMsg->to);
    result = script->ReceiveMessage(pMsg, pReply, FindDebugFlags(pMsg));
    if (m_SendingTo.Size() == 0)
        CriticalMsg(LogFmt("Index %d out of range", 0), "x:\\prj\\tech\\h\\dynarray.h", 0x34C);
    else
        m_SendingTo.SetSize(m_SendingTo.Size() - 1);
    return result;
}

// Dromed.exe 0x0062E4E0: E_FAIL when any script did not return S_OK.
HRESULT cScriptMan::DoSendMessage(cScrObj *obj, sScrMsg *pMsg, sMultiParm *pReply)
{
    cScrScriptInfo *info;
    HRESULT result = S_OK;

    for (info = obj->GetFirst(); info != NULL; info = info->pNext) {
        if (info->pScript == NULL)
            continue;
        if (DoSendDirect(info->pScript, pMsg, pReply) != S_OK)
            result = E_FAIL;
        if (pMsg->flags & kSMF_MsgBlock)
            break;
    }
    return result;
}

// Dromed.exe 0x0062E600: the message gets the current time; afterwards it
// is marked sent (also when no object has scripts).
HRESULT cScriptMan::SendMessage(sScrMsg *pMsg, sMultiParm *pReply)
{
    HRESULT result = S_OK;
    cScrObj *obj;

    if (m_ActiveObjs.GetCount() == 0) {
        pMsg->flags |= kSMF_MsgSent;
        return S_OK;
    }
    pMsg->time = GetTime();
    obj = m_ActiveObjs.Search(pMsg->to);
    if (obj != NULL) {
        result = DoSendMessage(obj, pMsg, pReply);
    } else if (pMsg->to == kScrObjIDAll) {
        tHashSetHandle handle;

        for (obj = m_ActiveObjs.GetFirst(handle); obj != NULL; obj = m_ActiveObjs.GetNext(handle)) {
            if (DoSendMessage(obj, pMsg, pReply) != S_OK)
                result = E_FAIL;
        }
    }
    ExecuteDeferredActions();
    pMsg->flags |= kSMF_MsgSent;
    return result;
}

// Dromed.exe 0x0062E740: the manager keeps a reference until the pump.
void cScriptMan::PostMessage(sScrMsg *pMsg)
{
    pMsg->AddRef();
    m_PostedMsgs.Append(pMsg);
    ExecuteDeferredActions();
}

// Dromed.exe 0x0062E7A0
cMultiParm cScriptMan::SendMessage2(ObjID from, ObjID to, const char *pszMessage, const cMultiParm &data,
                                    const cMultiParm &data2, const cMultiParm &data3)
{
    sScrMsg *msg = new sScrMsg(from, to, pszMessage, data, data2, data3);
    cMultiParm reply;

    SendMessage(msg, &reply);
    msg->Release();
    return reply;
}

// Dromed.exe 0x0062E8F0 (1.37 has no flags argument)
void cScriptMan::PostMessage2(ObjID from, ObjID to, const char *pszMessage, const cMultiParm &data,
                              const cMultiParm &data2, const cMultiParm &data3)
{
    sScrMsg *msg = new sScrMsg(from, to, pszMessage, data, data2, data3);

    PostMessage(msg);
    msg->Release();
}

// Dromed.exe 0x0062EA70: due time milliseconds from now; the ID is the
// timer handle.
tScrTimer cScriptMan::SetTimedMessage(sScrMsg *pMsg, ulong time, eScrTimedMsgKind kind)
{
    sScrTimedMsg *timed = new sScrTimedMsg;

    pMsg->AddRef();
    timed->pMsg = pMsg;
    timed->nextTime = GetTime() + time;
    timed->period = kind == kSTM_Periodic ? time : 0;
    timed->id = m_NextTimerID++;
    m_TimedMsgs.Append(timed);
    return (tScrTimer)timed->id;
}

// Dromed.exe 0x0062EB10: a "Timer" message (sScrTimerMsg) with the
// timer's name and data.
tScrTimer cScriptMan::SetTimedMessage2(ObjID to, const char *pszName, ulong time, eScrTimedMsgKind kind,
                                       const cMultiParm &data)
{
    sScrMsg *msg = new sScrTimerMsg(to, pszName, data);
    tScrTimer timer = SetTimedMessage(msg, time, kind);

    msg->Release();
    return timer;
}

// Dromed.exe 0x0062EC50: the last one moves into its place.
void cScriptMan::KillTimedMessage(tScrTimer timer)
{
    uint i;

    if (timer == NULL)
        return;
    for (i = 0; i < m_TimedMsgs.Size(); ++i) {
        if (m_TimedMsgs[i] != NULL && m_TimedMsgs[i]->id == (ulong)timer) {
            ReleaseTimedMsg(i);
            return;
        }
    }
}

// Dromed.exe 0x0062EDB0: the time is taken once, before the deferred
// actions; a pump within a pump only runs those.
int cScriptMan::PumpMessages()
{
    cDynArray<sScrTimedMsg *> timed;
    cDynArray<sScrMsg *> posted;
    cMultiParm reply;
    ulong time = GetTime();
    int i;
    uint n;

    ExecuteDeferredActions();
    if (m_fInPump)
        return 0;
    m_fInPump = TRUE;
    // The timed messages as they are now, held while they are sent.
    timed.SetSize(m_TimedMsgs.Size());
    for (n = 0; n < timed.Size(); ++n) {
        timed[n] = m_TimedMsgs[n];
        timed[n]->AddRef();
        timed[n]->pMsg->AddRef();
    }
    for (i = (int)timed.Size() - 1; i >= 0; --i) {
        sScrTimedMsg *msg = timed[(uint)i];

        if (msg->nextTime <= time) {
            if (msg->period == 0)
                KillTimedMessage((tScrTimer)msg->id);
            else
                msg->nextTime = time + msg->period;
            SendMessage(msg->pMsg, &reply);
        }
    }
    for (n = 0; n < timed.Size(); ++n) {
        timed[n]->pMsg->Release();
        timed[n]->Release();
    }
    timed.SetSize(0);
    // The posted messages are taken out first: messages posted now wait
    // for the next pump.
    posted.SetSize(m_PostedMsgs.Size());
    for (n = 0; n < posted.Size(); ++n)
        posted[n] = m_PostedMsgs[n];
    m_PostedMsgs.SetSize(0);
    for (n = 0; n < posted.Size(); ++n) {
        SendMessage(posted[n], &reply);
        posted[n]->Release();
    }
    m_fInPump = FALSE;
    return 0;
}

// Dromed.exe 0x0062F010
BOOL cScriptMan::IsScriptDataSet(const sScrDatumTag *pTag)
{
    return m_ScriptsData.Search(pTag) != NULL;
}

// Dromed.exe 0x0062F080: a copy; S_FALSE when not set.
HRESULT cScriptMan::GetScriptData(const sScrDatumTag *pTag, sMultiParm *pParm)
{
    sScrDatum *datum = m_ScriptsData.Search(pTag);

    if (datum == NULL)
        return S_FALSE;
    CopyParm(pParm, &datum->value);
    return S_OK;
}

// Dromed.exe 0x0062F190
HRESULT cScriptMan::SetScriptData(const sScrDatumTag *pTag, const sMultiParm *pParm)
{
    sScrDatum *datum = m_ScriptsData.Search(pTag);

    if (datum == NULL)
        datum = m_ScriptsData.Insert(new sScrDatum(pTag));
    CopyParm(&datum->value, pParm);
    return S_OK;
}

// Dromed.exe 0x0062F330: the old value is copied out, then the datum
// deleted; S_FALSE when not set.
HRESULT cScriptMan::ClearScriptData(const sScrDatumTag *pTag, sMultiParm *pParm)
{
    sScrDatum *datum = m_ScriptsData.Search(pTag);

    if (datum == NULL)
        return S_FALSE;
    CopyParm(pParm, &datum->value);
    m_ScriptsData.RemoveDatum(datum);
    delete datum;
    return S_OK;
}

// Dromed.exe 0x0062F8D0: all data of the object, or of one of its
// classes.
HRESULT cScriptMan::ClearScriptData(ObjID objId, const char *pszClass)
{
    tHashSetHandle handle;
    sScrDatum *datum, *next;

    for (datum = m_ScriptsData.GetFirst(handle); datum != NULL; datum = next) {
        next = m_ScriptsData.GetNext(handle);
        if (datum->objId == objId && (pszClass == NULL || strcmp(pszClass, datum->pszClass) == 0)) {
            m_ScriptsData.RemoveDatum(datum);
            delete datum;
        }
    }
    return S_OK;
}

// Dromed.exe 0x0062F4C0: S_FALSE when already traced.
HRESULT cScriptMan::AddTrace(ObjID obj, char *pszMessage, eScrTraceAction action, int iTraceLine)
{
    cScrTrace *trace = new cScrTrace(pszMessage, obj, action, iTraceLine);

    if (m_TracePointHash.Search(trace->m_Combo) != NULL) {
        delete trace;
        return S_FALSE;
    }
    m_TracePointHash.Insert(trace);
    return S_OK;
}

// Dromed.exe 0x0062F5E0
HRESULT cScriptMan::RemoveTrace(ObjID obj, char *pszMessage)
{
    char key[kScrMsgNameMax + 9];
    cScrTrace *trace;

    snprintf(key, sizeof(key), "%s:%d", pszMessage, obj);
    trace = m_TracePointHash.Search(key);
    if (trace == NULL)
        return S_FALSE;
    m_TracePointHash.RemoveByKey(trace->m_Combo);
    delete trace;
    return S_OK;
}

// Dromed.exe 0x0062F710
BOOL cScriptMan::GetTraceLine(int iTraceLine)
{
    return (m_iTraceLineMask & (1 << (iTraceLine & 31))) != 0;
}

// Dromed.exe 0x0062F730
void cScriptMan::SetTraceLine(int iTraceLine, BOOL bStatus)
{
    if (bStatus)
        m_iTraceLineMask |= 1 << (iTraceLine & 31);
    else
        m_iTraceLineMask &= ~(1 << (iTraceLine & 31));
}

// Dromed.exe 0x0062F770
int cScriptMan::GetTraceLineMask()
{
    return m_iTraceLineMask;
}

// Dromed.exe 0x0062F780
void cScriptMan::SetTraceLineMask(int iTraceLineMask)
{
    m_iTraceLineMask = iTraceLineMask;
}

// Dromed.exe 0x0062F7A0
const cScrTrace *cScriptMan::GetFirstTrace(tScrIter *pIter)
{
    tHashSetHandle *handle = new tHashSetHandle;

    *pIter = (tScrIter)handle;
    return m_TracePointHash.GetFirst(*handle);
}

// Dromed.exe 0x0062F7D0
const cScrTrace *cScriptMan::GetNextTrace(tScrIter *pIter)
{
    return m_TracePointHash.GetNext(*(tHashSetHandle *)*pIter);
}

// Dromed.exe 0x0062F7F0
void cScriptMan::EndTraceIter(tScrIter *pIter)
{
    delete (tHashSetHandle *)*pIter;
    *pIter = NULL;
}

// Dromed.exe 0x0062F810: the action of the message's trace point when its
// line is on.
eScrTraceAction cScriptMan::FindDebugFlags(sScrMsg *pMsg)
{
    char key[kScrMsgNameMax + 9];
    cScrTrace *trace;

    if (m_iTraceLineMask == 0)
        return kNoAction;
    snprintf(key, sizeof(key), "%s:%d", pMsg->message, pMsg->to);
    trace = m_TracePointHash.Search(key);
    if (trace == NULL || (m_iTraceLineMask & (1 << (trace->m_iTraceLine & 31))) == 0)
        return kNoAction;
    return trace->m_TraceAction;
}

// Dromed.exe 0x0062FA00: the manager's part of a save (SCRIPTSTATE),
// little-endian:
//   int posted; posted messages (PersistReadWrite: name[32] + fields)
//   int timed; per timed message: nextTime, period, the message
//     (PersistReadWrite), id
//   int data; per datum (hash order): sScrDatum::Persistence (no name)
//   int uninitialized; per script without its BeginScript: class[32], obj
//   BOOL "send BeginScript/EndScript"
// Loading forgets all objects first. 1.37 reads the uninitialized
// scripts' list and throws each entry away (the filter it switches on
// stays empty, so after a load no script gets a BeginScript again until
// PostLoad); the port does the same. Port: messages still held from
// before the load are released instead of overwritten (1.37 leaks them),
// a datum whose key is already set is dropped (1.37 keeps the old one and
// leaks the new), and a message of an unknown type is dropped.
HRESULT cScriptMan::SaveLoad(tPersistIOFunc pfnIO, void *pContextIO, BOOL fLoading)
{
    int count, i;
    uint n;

    if (fLoading)
        ForgetAllObjs();

    count = (int)m_PostedMsgs.Size();
    sPersistent::IOLE32(pfnIO, pContextIO, fLoading, &count);
    if (fLoading) {
        for (n = 0; n < m_PostedMsgs.Size(); ++n)
            m_PostedMsgs[n]->Release();
        m_PostedMsgs.SetSize(0);
        for (i = 0; i < count; ++i) {
            sPersistent *p = PersistReadWrite(NULL, pfnIO, pContextIO, TRUE);

            // Port: a type without a factory leaves the stream at an
            // unknown place (1.37 reads on from there); stop the load.
            if (p == NULL)
                return E_FAIL;
            m_PostedMsgs.Append(static_cast<sScrMsg *>(p));
        }
    } else {
        for (i = 0; i < count; ++i)
            PersistReadWrite(m_PostedMsgs[(uint)i], pfnIO, pContextIO, FALSE);
    }

    count = (int)m_TimedMsgs.Size();
    sPersistent::IOLE32(pfnIO, pContextIO, fLoading, &count);
    if (fLoading) {
        for (n = 0; n < m_TimedMsgs.Size(); ++n) {
            m_TimedMsgs[n]->pMsg->Release();
            m_TimedMsgs[n]->Release();
        }
        m_TimedMsgs.SetSize(0);
    }
    for (i = 0; i < count; ++i) {
        sScrTimedMsg *timed = fLoading ? new sScrTimedMsg : m_TimedMsgs[(uint)i];
        sPersistent *p;

        sPersistent::IOLE32(pfnIO, pContextIO, fLoading, &timed->nextTime);
        sPersistent::IOLE32(pfnIO, pContextIO, fLoading, &timed->period);
        p = PersistReadWrite(fLoading ? NULL : timed->pMsg, pfnIO, pContextIO, fLoading);
        sPersistent::IOLE32(pfnIO, pContextIO, fLoading, &timed->id);
        if (!fLoading)
            continue;
        if (p == NULL) {
            timed->Release();
            return E_FAIL; // port: as for a posted message
        }
        timed->pMsg = static_cast<sScrMsg *>(p);
        if (timed->id >= m_NextTimerID)
            m_NextTimerID = timed->id + 1;
        m_TimedMsgs.Append(timed);
    }

    count = (int)m_ScriptsData.GetCount();
    sPersistent::IOLE32(pfnIO, pContextIO, fLoading, &count);
    if (fLoading) {
        for (i = 0; i < count; ++i) {
            sScrDatum *datum = new sScrDatum;

            datum->ReadWrite(pfnIO, pContextIO, TRUE);
            if (m_ScriptsData.Insert(datum) != datum)
                delete datum;
        }
    } else {
        tHashSetHandle handle;
        sScrDatum *datum;

        for (datum = m_ScriptsData.GetFirst(handle); datum != NULL; datum = m_ScriptsData.GetNext(handle))
            datum->ReadWrite(pfnIO, pContextIO, FALSE);
    }

    if (!fLoading)
        count = m_ActiveObjs.CountUninitializedAll();
    sPersistent::IOLE32(pfnIO, pContextIO, fLoading, &count);
    if (fLoading) {
        m_ActiveObjs.SetInfoFlagsAll(kSIF_SentBegin);
        m_fFilterBeginMessages = TRUE;
        for (i = 0; i < count; ++i) {
            char className[kScrMaxClassName + 1];
            ObjID obj;

            pfnIO(pContextIO, className, sizeof(className));
            sPersistent::IOLE32(pfnIO, pContextIO, TRUE, &obj);
        }
        m_fSendBeginMessages = FALSE;
    } else {
        m_ActiveObjs.SaveScrInfo(pfnIO, pContextIO);
    }
    sPersistent::IOLE32(pfnIO, pContextIO, fLoading, &m_fSendBeginMessages);
    return S_OK;
}

// Dromed.exe 0x0062FF70
void cScriptMan::PostLoad()
{
    m_fFilterBeginMessages = FALSE;
    m_NeedBeginMessage.Clear();
}

// Dromed.exe 0x0062FFB0
void cScriptMan::DeferAction(int action, ObjID objId, const char **ppszClasses, uint n)
{
    m_DeferredActions.Append(new sScrDeferredAction(action, objId, ppszClasses, n));
}

// Dromed.exe 0x00630060: only with nothing being sent, never nested;
// actions added meanwhile run in the same pass.
void cScriptMan::ExecuteDeferredActions()
{
    static BOOL s_fExecuting = FALSE;
    uint i;

    if (m_SendingTo.Size() != 0 || s_fExecuting)
        return;
    s_fExecuting = TRUE;
    for (i = 0; i < m_DeferredActions.Size(); ++i) {
        sScrDeferredAction *action = m_DeferredActions[i];

        switch (action->action) {
        case kSDA_SetObjScripts:
            SetObjScripts(action->objId, action->ppszClasses, action->nClasses);
            break;
        case kSDA_ForgetObj:
            if (action->objId == kScrObjIDAll)
                ForgetAllObjs();
            else
                ForgetObj(action->objId);
            break;
        default:
            CriticalMsg("Unknown case", kFile, 0x471);
        }
        delete action;
    }
    m_DeferredActions.SetSize(0);
    s_fExecuting = FALSE;
}
