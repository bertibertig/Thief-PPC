// Thief PPC: x:\prj\tech\libsrc\script\scrptapi.h: the script manager's
// interfaces.
//
// IScriptMan (cScriptMan, scrptman.cpp) knows the script classes of the
// loaded modules, gives objects their scripts (one IScript per class and
// object), routes messages to them (sent at once, posted for the next
// PumpMessages, timed), keeps the scripts' data and saves all of it.
// IScriptModule is a module's list of classes (sScrClassDesc); a class's
// factory makes the IScript for an object. Its slot order below is
// 1.37's (vtable 0x0069A0F0); EndClassIter and EndTraceIter share one
// function there.
//
// Port: modules are linked into the program, not loaded from .osm DLLs;
// AddModule finds them by name in a registry (ScriptModuleRegister,
// scrptmod.cpp).
#ifndef SCRPTAPI_H
#define SCRPTAPI_H

#include <stdio.h>

#include "comtools.h"
#include "multparm.h"
#include "persist.h"
#include "scrptmsg.h"
#include "scrpttyp.h"

struct IScriptMan;
struct IScript;
struct IScriptModule;
struct Datapath;

DECLARE_LG_GUID(IID_IScriptMan);
DECLARE_LG_GUID(IID_IScript);
DECLARE_LG_GUID(IID_IScriptModule);

typedef ulong (*tScrTimeFunc)(void);

#define kScrRootScript "Object"
#define kScrObjIDAll 0x7FFFFFFF
#define kScrMaxClassName 31
#define kScrMaxModuleName 255

struct tScrIter__;
typedef tScrIter__ *tScrIter;
struct tScrTimer__;
typedef tScrTimer__ *tScrTimer; // the timer's id

typedef IScript *(*tScriptFactory)(const char *pszClass, ObjID objId);

// A module's entry point (_ScriptModuleInit@20 in an .osm): the module's
// file name, the manager, the print function, the allocator (NULL in the
// port), the new module.
typedef BOOL (*tScriptModuleInitFunc)(const char *pszName, IScriptMan *pScriptMan, tScriptPrintFunc pPrintFunc,
                                      IUnknown *pMalloc, IScriptModule **ppModule);

struct sScrClassDesc {
    const char *pszModule;
    const char *pszClass;
    const char *pszBaseClass;
    tScriptFactory pfnFactory; // +0x0C
};

enum eScrTimedMsgKind {
    kSTM_OneShot = 0,
    kSTM_Periodic = 1
};

enum eScrTraceAction {
    kNoAction = 0,
    kBreak = 1,
    kSpew = 2
};

// A trace point (0x34 bytes): the object, the action, the trace line
// (0..31) and the key "message:object".
class cScrTrace {
public:
    cScrTrace(const char *pszMessage, ObjID hostObjID, eScrTraceAction traceAction, int iTraceLine);

    ObjID m_HostObjID;
    eScrTraceAction m_TraceAction;
    int m_iTraceLine;
    char m_Combo[kScrMsgNameMax + 9];
};

struct sScrDatumTag {
    ObjID objId;
    const char *pszClass;
    const char *pszName;
};

struct IScriptMan : public IUnknown {
    virtual HRESULT GameInit() = 0;                                              // 0x0C
    virtual HRESULT GameEnd() = 0;                                               // 0x10
    virtual HRESULT BeginScripts() = 0;                                          // 0x14
    virtual HRESULT EndScripts() = 0;                                            // 0x18
    virtual HRESULT SetModuleDatapath(const Datapath *pDatapath) = 0;            // 0x1C
    virtual HRESULT AddModule(const char *pszModule) = 0;                        // 0x20
    virtual HRESULT RemoveModule(const char *pszModule) = 0;                     // 0x24
    virtual HRESULT ClearModules() = 0;                                          // 0x28
    virtual HRESULT ExposeService(IUnknown *pService, const GUID *pGuid) = 0;    // 0x2C
    virtual IUnknown *GetService(const GUID *pGuid) = 0;                         // 0x30
    virtual const sScrClassDesc *GetFirstClass(tScrIter *pIter) = 0;             // 0x34
    virtual const sScrClassDesc *GetNextClass(tScrIter *pIter) = 0;              // 0x38
    virtual void EndClassIter(tScrIter *pIter) = 0;                              // 0x3C
    virtual const sScrClassDesc *GetClass(const char *pszClass) = 0;             // 0x40
    virtual HRESULT SetObjScripts(ObjID objId, const char **ppszClasses, uint n) = 0; // 0x44
    virtual HRESULT ForgetObj(ObjID objId) = 0;                                  // 0x48
    virtual HRESULT ForgetAllObjs() = 0;                                         // 0x4C
    virtual BOOL WantsMessage(ObjID objId, const char *pszMessage) = 0;          // 0x50
    virtual HRESULT SendMessage(sScrMsg *pMsg, sMultiParm *pReply) = 0;          // 0x54
    virtual void KillTimedMessage(tScrTimer timer) = 0;                          // 0x58
    virtual int PumpMessages() = 0;                                              // 0x5C
    virtual void PostMessage(sScrMsg *pMsg) = 0;                                 // 0x60
    virtual tScrTimer SetTimedMessage(sScrMsg *pMsg, ulong time, eScrTimedMsgKind kind) = 0; // 0x64
    virtual cMultiParm SendMessage2(ObjID from, ObjID to, const char *pszMessage, const cMultiParm &data,
                                    const cMultiParm &data2, const cMultiParm &data3) = 0; // 0x68
    virtual void PostMessage2(ObjID from, ObjID to, const char *pszMessage, const cMultiParm &data,
                              const cMultiParm &data2, const cMultiParm &data3) = 0; // 0x6C
    virtual tScrTimer SetTimedMessage2(ObjID to, const char *pszName, ulong time, eScrTimedMsgKind kind,
                                       const cMultiParm &data) = 0;                // 0x70
    virtual BOOL IsScriptDataSet(const sScrDatumTag *pTag) = 0;                  // 0x74
    virtual HRESULT GetScriptData(const sScrDatumTag *pTag, sMultiParm *pParm) = 0; // 0x78
    virtual HRESULT SetScriptData(const sScrDatumTag *pTag, const sMultiParm *pParm) = 0; // 0x7C
    virtual HRESULT ClearScriptData(const sScrDatumTag *pTag, sMultiParm *pParm) = 0; // 0x80
    virtual HRESULT AddTrace(ObjID obj, char *pszMessage, eScrTraceAction action, int iTraceLine) = 0; // 0x84
    virtual HRESULT RemoveTrace(ObjID obj, char *pszMessage) = 0;                // 0x88
    virtual BOOL GetTraceLine(int iTraceLine) = 0;                               // 0x8C
    virtual void SetTraceLine(int iTraceLine, BOOL bStatus) = 0;                 // 0x90
    virtual int GetTraceLineMask() = 0;                                          // 0x94
    virtual void SetTraceLineMask(int iTraceLineMask) = 0;                       // 0x98
    virtual const cScrTrace *GetFirstTrace(tScrIter *pIter) = 0;                 // 0x9C
    virtual const cScrTrace *GetNextTrace(tScrIter *pIter) = 0;                  // 0xA0
    virtual void EndTraceIter(tScrIter *pIter) = 0;                              // 0xA4
    virtual HRESULT SaveLoad(tPersistIOFunc pfnIO, void *pContextIO, BOOL fLoading) = 0; // 0xA8
    virtual void PostLoad() = 0;                                                 // 0xAC
};

struct IScript : public IUnknown {
    virtual const char *GetClassName() = 0;                                      // 0x0C
    virtual HRESULT ReceiveMessage(sScrMsg *pMsg, sMultiParm *pReply, eScrTraceAction debugAction) = 0; // 0x10
};

struct IScriptModule : public IUnknown {
    virtual const char *GetName() = 0;                                           // 0x0C
    virtual const sScrClassDesc *GetFirstClass(tScrIter *pIter) = 0;             // 0x10
    virtual const sScrClassDesc *GetNextClass(tScrIter *pIter) = 0;              // 0x14
    virtual void EndClassIter(tScrIter *pIter) = 0;                              // 0x18
};

// Dromed.exe 0x0062CD90: the manager joins the aggregate outer (needed);
// pfnTime gives the messages' time, pfnPrint is handed to the modules.
// ppScriptMan is not set (as in 1.37): get it from the aggregate.
HRESULT _ScriptManCreate(REFIID id, IScriptMan **ppScriptMan, IUnknown *pOuter, tScrTimeFunc pfnTime,
                         tScriptPrintFunc pfnPrint);

// Port (scrptmod.cpp): a linked-in module under its base name ("gen" for
// gen.osm, compared without case). AddModule("gen") then calls pfnInit
// as the .osm's _ScriptModuleInit would be. FALSE when the table is full.
BOOL ScriptModuleRegister(const char *pszName, tScriptModuleInitFunc pfnInit);
// Removes all registrations (host tests).
void ScriptModuleRegistryClear();

#endif
