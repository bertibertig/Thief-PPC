// Thief PPC host tests: a script manager that does nothing (every
// IScriptMan slot stubbed), for the tests that link modules sending script
// messages (quest.cpp, drkdiff.cpp). A test that wants to see the messages
// derives from it and overrides SendMessage. Needs IID_IScriptMan defined
// by the test and -iquote retro68/Tech/script.
#ifndef SCRIPT_STUBS_H
#define SCRIPT_STUBS_H

#include "aggmemb.h"
#include "scrptapi.h"

class cTestScriptMan : public IScriptMan {
public:
    virtual HRESULT QueryInterface(REFIID, void **ppObject)
    {
        *ppObject = NULL;
        return E_NOINTERFACE;
    }
    virtual ULONG AddRef() { return 1; }
    virtual ULONG Release() { return 1; }
    virtual HRESULT GameInit() { return S_OK; }
    virtual HRESULT GameEnd() { return S_OK; }
    virtual HRESULT BeginScripts() { return S_OK; }
    virtual HRESULT EndScripts() { return S_OK; }
    virtual HRESULT SetModuleDatapath(const Datapath *) { return S_OK; }
    virtual HRESULT AddModule(const char *) { return E_FAIL; }
    virtual HRESULT RemoveModule(const char *) { return S_FALSE; }
    virtual HRESULT ClearModules() { return S_OK; }
    virtual HRESULT ExposeService(IUnknown *, const GUID *) { return S_OK; }
    virtual IUnknown *GetService(const GUID *) { return NULL; }
    virtual const sScrClassDesc *GetFirstClass(tScrIter *) { return NULL; }
    virtual const sScrClassDesc *GetNextClass(tScrIter *) { return NULL; }
    virtual void EndClassIter(tScrIter *) {}
    virtual const sScrClassDesc *GetClass(const char *) { return NULL; }
    virtual HRESULT SetObjScripts(ObjID, const char **, uint) { return S_FALSE; }
    virtual HRESULT ForgetObj(ObjID) { return S_OK; }
    virtual HRESULT ForgetAllObjs() { return S_OK; }
    virtual BOOL WantsMessage(ObjID, const char *) { return FALSE; }
    virtual HRESULT SendMessage(sScrMsg *, sMultiParm *) { return S_OK; }
    virtual void KillTimedMessage(tScrTimer) {}
    virtual int PumpMessages() { return 0; }
    virtual void PostMessage(sScrMsg *) {}
    virtual tScrTimer SetTimedMessage(sScrMsg *, ulong, eScrTimedMsgKind) { return NULL; }
    virtual cMultiParm SendMessage2(ObjID, ObjID, const char *, const cMultiParm &, const cMultiParm &,
                                    const cMultiParm &)
    {
        return cMultiParm();
    }
    virtual void PostMessage2(ObjID, ObjID, const char *, const cMultiParm &, const cMultiParm &, const cMultiParm &)
    {
    }
    virtual tScrTimer SetTimedMessage2(ObjID, const char *, ulong, eScrTimedMsgKind, const cMultiParm &)
    {
        return NULL;
    }
    virtual BOOL IsScriptDataSet(const sScrDatumTag *) { return FALSE; }
    virtual HRESULT GetScriptData(const sScrDatumTag *, sMultiParm *) { return E_FAIL; }
    virtual HRESULT SetScriptData(const sScrDatumTag *, const sMultiParm *) { return E_FAIL; }
    virtual HRESULT ClearScriptData(const sScrDatumTag *, sMultiParm *) { return E_FAIL; }
    virtual HRESULT AddTrace(ObjID, char *, eScrTraceAction, int) { return E_FAIL; }
    virtual HRESULT RemoveTrace(ObjID, char *) { return E_FAIL; }
    virtual BOOL GetTraceLine(int) { return FALSE; }
    virtual void SetTraceLine(int, BOOL) {}
    virtual int GetTraceLineMask() { return 0; }
    virtual void SetTraceLineMask(int) {}
    virtual const cScrTrace *GetFirstTrace(tScrIter *) { return NULL; }
    virtual const cScrTrace *GetNextTrace(tScrIter *) { return NULL; }
    virtual void EndTraceIter(tScrIter *) {}
    virtual HRESULT SaveLoad(tPersistIOFunc, void *, BOOL) { return S_OK; }
    virtual void PostLoad() {}
};

static void TestScriptManCreate(IUnknown *outer, IScriptMan *scriptMan)
{
    sAggAddInfo info;

    info.pID = &IID_IScriptMan;
    info.pszName = "IID_IScriptMan";
    info.pAggregated = scriptMan;
    info.pControl = CreateComplexAggregateControl(NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    info.controlPriority = 0x1000;
    info.pControlConstraints = NULL;
    AddToAggregate(outer, &info, 1);
    info.pControl->Release();
}

#endif
