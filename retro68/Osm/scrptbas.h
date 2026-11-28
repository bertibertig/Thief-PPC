// Thief PPC: r:\prj\campatch\scripts\rel_h\scrptbas.h (and scrptbas.cpp):
// the framework every OSM script module is built on, compiled into each
// .osm in 1.37 (addresses below are miss01.osm's; gen.osm has the same
// code).
//
// - cScript (0x10 bytes: IScript vtable, references +0x04, the host
//   object self +0x08, the current message's time m_time +0x0C): one
//   script of a class on an object. A class names the messages it handles
//   in DoAddMsgMaps (once per class, the first time a script of it is
//   made: Init); ReceiveMessage looks the message up in the map shared by
//   all classes, keyed by (class name, message name; the message without
//   case), and calls the entry's router, a member of the class that calls
//   the message's virtual handler. A message without an entry goes to
//   OnMessage_.
// - cScriptModule: the module's name and its class list, which the
//   script manager walks.
// - The module's globals: the manager and print function its init gets,
//   and the script services it holds.
//
// Port deviation: the classes are linked into the program, and two
// modules (gen and miss01, which carries gen's classes as well) share
// them; each module's table names its classes (gen.cpp, miss01.cpp). The
// services are taken when the first module is loaded and released when
// the last one goes (1.37: at the DLL's load and unload).
#ifndef SCRPTBAS_H
#define SCRPTBAS_H

#include "dynarray.h"
#include "objscrt.h"
#include "scrptapi.h"

struct IObjectScriptService;
struct ILinkScriptService;
struct ILinkToolsScriptService;
struct IDataScriptService;
struct IQuestScriptService;
struct IDebugScriptService;
struct IPropertyScriptService;
struct IDoorScriptService;
struct ILockedScriptService;
struct IPhysSrv;

// The module's g_pScriptMan and g_pPrint (renamed: the engine has its own
// g_pScriptMan).
extern IScriptMan *g_pOsmScriptMan;
extern tScriptPrintFunc g_pOsmPrint;

// The services the reconstructed classes call ("Object", "Link", ... in
// 1.37, each its own global of the module set at CRT init).
extern IObjectScriptService *g_pObjectSrv;
extern ILinkScriptService *g_pLinkSrv;
extern ILinkToolsScriptService *g_pLinkToolsSrv;
extern IDataScriptService *g_pDataSrv;
extern IQuestScriptService *g_pQuestSrv;
extern IDebugScriptService *g_pDebugSrv;
extern IPropertyScriptService *g_pPropertySrv;
extern IDoorScriptService *g_pDoorSrv;
extern ILockedScriptService *g_pLockedSrv;
extern IPhysSrv *g_pPhysSrv;

class cScript;
class linkref;

// The script side of 1.37's class link (rel_h's linkscpt.h): the link's
// destination through LinkTools.LinkGet (miss01.osm 0x100475E0,
// link::To) and a field of its data through LinkTools.LinkGetData
// (0x10049B20, link::GetData; NULL: the data's only field).
object ScrLinkTo(const linkref &l);
cMultiParm ScrLinkGetData(const linkref &l, const char *pszField = NULL);

// A message's router: a member of the class, called with the message and
// the reply.
typedef void (cScript::*tScrMsgRouter)(sScrMsg *pMsg, cMultiParm *pReply);

#define SCRIPT_ROUTER(func) (static_cast<tScrMsgRouter>(func))

class cScript : public IScript {
public:
    cScript(const char *pszName, ObjID iHostObjId);

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef();
    virtual ULONG Release();
    // GetClassName (0x0C) is each class's.
    // miss01.osm 0x10002220
    virtual HRESULT ReceiveMessage(sScrMsg *pMsg, sMultiParm *pReply, eScrTraceAction debugAction);
    // miss01.osm 0x10002740
    virtual ~cScript();

    // miss01.osm 0x10002150: the class's message map, the first time.
    void Init();

protected:
    virtual void OnFinalRelease();                                     // 0x18
    virtual void OnMessage_(sScrMsg &msg, cMultiParm *pReply);         // 0x1C
    virtual void OnBeginScript_(sScrMsg &msg, cMultiParm *pReply);     // 0x20
    virtual void OnEndScript_(sScrMsg &msg, cMultiParm *pReply);       // 0x24
    virtual void OnTimer_(sScrTimerMsg &msg, cMultiParm *pReply);      // 0x28
    virtual void DoAddMsgMaps();                                       // 0x2C

    // miss01.osm 0x10002400: the class's router for the message.
    void AddMsgMapEntry(const char *pszMessage, tScrMsgRouter router);

    // miss01.osm 0x1000D4F0: posted from the host object.
    void PostMessage(ObjID to, const char *pszMessage, const cMultiParm &data = cMultiParm(),
                     const cMultiParm &data2 = cMultiParm(), const cMultiParm &data3 = cMultiParm());
    // miss01.osm 0x100075E0: sent from the host object.
    cMultiParm SendMessage(ObjID to, const char *pszMessage, const cMultiParm &data = cMultiParm(),
                           const cMultiParm &data2 = cMultiParm(), const cMultiParm &data3 = cMultiParm());
    // The script's data, kept by the script manager per (object, class,
    // name) and saved with the game: GetData gives an empty value for data
    // never set. (1.37's SetData also returns the value.)
    cMultiParm GetData(const char *pszName);                        // miss01.osm 0x10005780
    void SetData(const char *pszName, const cMultiParm &value);     // miss01.osm 0x10004EC0
    BOOL IsDataSet(const char *pszName);                            // miss01.osm 0x10004E20
    cMultiParm ClearData(const char *pszName);                      // miss01.osm 0x10005E60
    // miss01.osm 0x10005140 (and 0x1001E240 for the host object): a timer
    // message "Timer" named pszName, time seconds from now.
    tScrTimer SetOneShotTimer(ObjID to, const char *pszName, float time, const cMultiParm &data = cMultiParm());
    tScrTimer SetOneShotTimer(const char *pszName, float time, const cMultiParm &data = cMultiParm())
    {
        return SetOneShotTimer(self, pszName, time, data);
    }
    // miss01.osm 0x1000C350
    void KillTimer(tScrTimer timer);
    // miss01.osm 0x1000DB30: the current message's time.
    ulong GetTime() const { return m_time; }
    ObjID ObjId() const { return self; }

    ObjID self;    // +0x08
    ulong m_time;  // +0x0C

private:
    void RouteBeginScript(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteEndScript(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteTimer(sScrMsg *pMsg, cMultiParm *pReply);

    ULONG m_nRefs; // +0x04

    cScript(const cScript &);
    cScript &operator=(const cScript &);
};

// A class of a module: its name, its base class's and its factory
// (1.37's cScriptClassInstaller arguments, miss01.osm 0x100033B0).
struct sScrClassInstall {
    const char *pszClass;
    const char *pszBaseClass;
    tScriptFactory pfnFactory;
};

// The factory of a class whose constructor takes (name, object): a new
// script, Init'ed (MakeRootScript, miss01.osm 0x1004049E, and its kin).
template <class SCRIPT>
IScript *MakeScript(const char *pszClass, ObjID objId)
{
    SCRIPT *script = new SCRIPT(pszClass, objId);

    script->Init();
    return script;
}

class cScriptModule : public IScriptModule {
public:
    // miss01.osm 0x10001960
    cScriptModule(const sScrClassInstall *pClasses, uint nClasses);

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef();
    virtual ULONG Release();
    // miss01.osm 0x100019A0
    virtual const char *GetName();
    // miss01.osm 0x100019C0, 0x10001A10, 0x10001A60
    virtual const sScrClassDesc *GetFirstClass(tScrIter *pIter);
    virtual const sScrClassDesc *GetNextClass(tScrIter *pIter);
    virtual void EndClassIter(tScrIter *pIter);

    // The module's _ScriptModuleInit (miss01.osm 0x1003FB3B): the globals
    // set, the name the file's, the module in *ppModule.
    BOOL ModuleInit(const char *pszName, IScriptMan *pScriptMan, tScriptPrintFunc pPrintFunc,
                    IScriptModule **ppModule);

private:
    // miss01.osm 0x10001E40: the first 255 characters.
    void SetName(const char *pszName);

    const sScrClassInstall *m_pClasses;
    uint m_nClasses;
    ULONG m_nRefs;
    cDynArray<sScrClassDesc> m_Classes; // +0x08
    char m_szName[kScrMaxModuleName + 1]; // +0x10
};

#endif
