// Thief PPC: x:\prj\tech\libsrc\script\scrptman.h: the script manager,
// cScriptMan (IScriptMan, scrptapi.h), a member of the application
// aggregate (priority 0x1000).
//
// 1.37's cScriptMan is 0x107 bytes, packed: the IScriptMan vtable +0x00,
// outer +0x04, the aggregate member control +0x08, the stack of objects a
// message is being sent to (cDynArray<int>) +0x10, the objects with
// scripts (cScrObjsTable) +0x18, "send BeginScript/EndScript" +0x2C, the
// BeginScript filter (cDynArray of sScrObjFilterTag) +0x30, "filter the
// BeginScripts" +0x38, "in PumpMessages" +0x3C, the services +0x40, the
// scripts' data +0x54, the modules' Datapath +0x68, the modules +0xAF,
// the classes by name +0xB7, the posted messages +0xCB, the timed
// messages +0xD3, the time function +0xDB, the next timer ID +0xDF, the
// deferred actions +0xE3, the print function +0xEB, the trace points
// +0xEF, the trace line mask +0x103 (1 at start).
#ifndef SCRPTMAN_H
#define SCRPTMAN_H

#include "datapath.h"
#include "dynarray.h"
#include "hashfns.h"
#include "hashset.h"
#include "scrobj.h"
#include "scrptapi.h"
#include "smodinfo.h"

// A service exposed to the scripts (8 bytes).
struct sServiceTableEntry {
    IUnknown *pService;
    const GUID *pGuid;
};

struct cGuidHashFuncs {
    static uint Hash(const GUID *guid) { return HashGUID(guid); }
    static BOOL IsEqual(const GUID *a, const GUID *b) { return IsEqualGUID(a, b); }
};

class cScrServiceTable : public cHashSet<sServiceTableEntry *, const GUID *, cGuidHashFuncs> {
public:
    // Dromed.exe 0x0062CE30
    ~cScrServiceTable() { DestroyAll(); }
    // cHashSet::DestroyAll: deletes the entries (the services keep the
    // reference ExposeService added, as in 1.37).
    void DestroyAll();

protected:
    virtual tHashSetKey GetKey(tHashSetNode node) const { return (tHashSetKey)((sServiceTableEntry *)node)->pGuid; }
};

struct cCaselessStringHashFuncs {
    static uint Hash(const char *key) { return HashStringCaseless(key); }
    static BOOL IsEqual(const char *a, const char *b) { return _stricmp(a, b) == 0; }
};

// The classes of the loaded modules by name (case-insensitive).
class cScrClassDescTable : public cHashSet<sScrClassDesc *, const char *, cCaselessStringHashFuncs> {
protected:
    virtual tHashSetKey GetKey(tHashSetNode node) const { return (tHashSetKey)((sScrClassDesc *)node)->pszClass; }
};

// cStrIHashSet<cScrTrace *> keyed by "message:object".
class cScrTracePointHash : public cHashSet<cScrTrace *, const char *, cCaselessStringHashFuncs> {
public:
    ~cScrTracePointHash();

protected:
    virtual tHashSetKey GetKey(tHashSetNode node) const { return (tHashSetKey)((cScrTrace *)node)->m_Combo; }
};

// A timed message (0x18 bytes): IUnknown vtable, references, the message
// +0x08, the next time +0x0C, the period +0x10 (0 for one shot), the ID
// +0x14.
struct sScrTimedMsg : public IUnknown {
    sScrTimedMsg() : pMsg(NULL), nextTime(0), period(0), id(0), m_nRefs(1) {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release()
    {
        ULONG refs = --m_nRefs;

        if (refs == 0)
            delete this;
        return refs;
    }

    sScrMsg *pMsg;
    ulong nextTime;
    ulong period;
    ulong id;

private:
    virtual ~sScrTimedMsg() {}

    ULONG m_nRefs;
};

enum eScrDeferredActions {
    kSDA_SetObjScripts = 0,
    kSDA_ForgetObj = 1
};

// An action asked for while a message was being sent to its object (0x10
// bytes: action, object, strdup'ed class names, count).
struct sScrDeferredAction {
    sScrDeferredAction(int a, ObjID o, const char **classes, uint n);
    ~sScrDeferredAction();

    int action;
    ObjID objId;
    const char **ppszClasses;
    uint nClasses;
};

class cScriptMan;
extern cScriptMan *g_pScriptMan;

class cScriptMan : public IScriptMan {
public:
    cScriptMan(IUnknown *outer, tScrTimeFunc pfnTime, tScriptPrintFunc pfnPrint);
    virtual ~cScriptMan();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual HRESULT GameInit();
    virtual HRESULT GameEnd();
    virtual HRESULT BeginScripts();
    virtual HRESULT EndScripts();
    virtual HRESULT SetModuleDatapath(const Datapath *pDatapath);
    virtual HRESULT AddModule(const char *pszModule);
    virtual HRESULT RemoveModule(const char *pszModule);
    virtual HRESULT ClearModules();
    virtual HRESULT ExposeService(IUnknown *pService, const GUID *pGuid);
    virtual IUnknown *GetService(const GUID *pGuid);
    virtual const sScrClassDesc *GetFirstClass(tScrIter *pIter);
    virtual const sScrClassDesc *GetNextClass(tScrIter *pIter);
    virtual void EndClassIter(tScrIter *pIter);
    virtual const sScrClassDesc *GetClass(const char *pszClass);
    virtual HRESULT SetObjScripts(ObjID objId, const char **ppszClasses, uint n);
    virtual HRESULT ForgetObj(ObjID objId);
    virtual HRESULT ForgetAllObjs();
    virtual BOOL WantsMessage(ObjID objId, const char *pszMessage);
    virtual HRESULT SendMessage(sScrMsg *pMsg, sMultiParm *pReply);
    virtual void KillTimedMessage(tScrTimer timer);
    virtual int PumpMessages();
    virtual void PostMessage(sScrMsg *pMsg);
    virtual tScrTimer SetTimedMessage(sScrMsg *pMsg, ulong time, eScrTimedMsgKind kind);
    virtual cMultiParm SendMessage2(ObjID from, ObjID to, const char *pszMessage, const cMultiParm &data,
                                    const cMultiParm &data2, const cMultiParm &data3);
    virtual void PostMessage2(ObjID from, ObjID to, const char *pszMessage, const cMultiParm &data,
                              const cMultiParm &data2, const cMultiParm &data3);
    virtual tScrTimer SetTimedMessage2(ObjID to, const char *pszName, ulong time, eScrTimedMsgKind kind,
                                       const cMultiParm &data);
    virtual BOOL IsScriptDataSet(const sScrDatumTag *pTag);
    virtual HRESULT GetScriptData(const sScrDatumTag *pTag, sMultiParm *pParm);
    virtual HRESULT SetScriptData(const sScrDatumTag *pTag, const sMultiParm *pParm);
    virtual HRESULT ClearScriptData(const sScrDatumTag *pTag, sMultiParm *pParm);
    virtual HRESULT AddTrace(ObjID obj, char *pszMessage, eScrTraceAction action, int iTraceLine);
    virtual HRESULT RemoveTrace(ObjID obj, char *pszMessage);
    virtual BOOL GetTraceLine(int iTraceLine);
    virtual void SetTraceLine(int iTraceLine, BOOL bStatus);
    virtual int GetTraceLineMask();
    virtual void SetTraceLineMask(int iTraceLineMask);
    virtual const cScrTrace *GetFirstTrace(tScrIter *pIter);
    virtual const cScrTrace *GetNextTrace(tScrIter *pIter);
    virtual void EndTraceIter(tScrIter *pIter);
    virtual HRESULT SaveLoad(tPersistIOFunc pfnIO, void *pContextIO, BOOL fLoading);
    virtual void PostLoad();

    HRESULT DoForgetObj(cScrObj *obj);
    HRESULT DoSendMessage(cScrObj *obj, sScrMsg *pMsg, sMultiParm *pReply);
    // One script gets the message, with its object on the sending stack
    // (inline in 1.37: DoSendMessage, cScrObj::DispatchBeginScripts).
    HRESULT DoSendDirect(IScript *script, sScrMsg *pMsg, sMultiParm *pReply);
    HRESULT ClearScriptData(ObjID objId, const char *pszClass);
    ulong GetTime() { return m_pfnTime(); }

private:
    // scrptmod.cpp
    BOOL LoadModule(const char *pszFileName, sScrModuleInfo *info);
    void FreeModule(sScrModuleInfo *info);

    void LoadClasses();
    void DeferAction(int action, ObjID objId, const char **ppszClasses, uint n);
    void ExecuteDeferredActions();
    eScrTraceAction FindDebugFlags(sScrMsg *pMsg);
    void DispatchBeginScripts();
    BOOL IsSendingTo(ObjID objId);
    void ReleaseTimedMsg(uint index);

    static HRESULT ControlRelease(void *manager)
    {
        delete (cScriptMan *)manager;
        return S_OK;
    }

    IUnknown *m_pOuter;
    cDynArray<int> m_SendingTo;
    cScrObjsTable m_ActiveObjs;
    BOOL m_fSendBeginMessages;
    cScrObjFilter m_NeedBeginMessage;
    BOOL m_fFilterBeginMessages;
    BOOL m_fInPump;
    cScrServiceTable m_Services;
    cScriptsData m_ScriptsData;
    Datapath m_Datapath;
    cScrModuleInfoTable m_Modules;
    cScrClassDescTable m_ClassDescs;
    cDynArray<sScrMsg *> m_PostedMsgs;
    cDynArray<sScrTimedMsg *> m_TimedMsgs;
    tScrTimeFunc m_pfnTime;
    ulong m_NextTimerID;
    cDynArray<sScrDeferredAction *> m_DeferredActions;
    tScriptPrintFunc m_pfnPrint;
    cScrTracePointHash m_TracePointHash;
    int m_iTraceLineMask;
};

#endif
