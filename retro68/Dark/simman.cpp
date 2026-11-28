// Thief PPC: src\sim\simman.cpp (Dromed.exe module simman.obj), the sim
// manager: an aggregate member (IID_ISimManager, priority 0x4000) that
// remembers the last sim message and sends each one to its listeners
// (cDispatch<cBaseSimMan>, idispat_.h) and, on start and stop, as the
// "Sim" script message (sSimMsg, simscrm.h) to every concrete object's
// scripts. It also begins and ends the scripts (IScriptMan) around it.
//
// Port: the SIM_MAN block's save side follows with the tag file write
// side.

#include "simman.h"

#include <string.h>

#include "aggmemb.h"
#include "appagg.h"
#include "dbasemsg.h"
#include "lg.h"
#include "iobjsys.h"
#include "scrptapi.h"
#include "simscrm.h"
#include "tagfile.h"

DEFINE_LG_GUID(IID_ISimManager, 0x319);

// A listener in the dispatcher's list (dlist.h node: next, prev, desc).
struct sSimListener {
    sSimListener *pNext;
    sSimListener *pPrev;
    sDispatchListenerDesc desc;
};

class cSimMan : public ISimManager {
public:
    cSimMan(IUnknown *outer);
    virtual ~cSimMan();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual HRESULT Listen(const sDispatchListenerDesc *desc);
    virtual HRESULT Unlisten(const GUID *id);
    virtual HRESULT SendMsg(const sDispatchMsg *msg);
    virtual HRESULT StartSim();
    virtual HRESULT SuspendSim();
    virtual HRESULT StopSim();
    virtual ulong LastMsg();
    virtual HRESULT DatabaseMsg(ulong msg, ITagFile *file);

private:
    HRESULT Send(ulong kind);
    static HRESULT ControlRelease(void *simMan)
    {
        delete (cSimMan *)simMan;
        return S_OK;
    }

    IUnknown *m_pOuter;      // +0x04
    sSimListener *m_pFirst;  // +0x10
    sSimListener *m_pLast;   // +0x14
    int m_nListeners;        // +0x18
    ulong m_LastMsg;         // +0x1C
};

// Dromed.exe 0x0044D5F0 (the constructor is inlined there)
cSimMan::cSimMan(IUnknown *outer) : m_pOuter(outer), m_pFirst(NULL), m_pLast(NULL), m_nListeners(0), m_LastMsg(0)
{
    sAggAddInfo info;

    if (outer != NULL) {
        info.pID = &IID_ISimManager;
        info.pszName = "IID_ISimManager";
        info.pAggregated = this;
        info.pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, NULL, NULL, NULL);
        info.controlPriority = 0x4000;
        info.pControlConstraints = NULL;
        AddToAggregate(outer, &info, 1);
        info.pControl->Release();
    }
}

// Dromed.exe 0x0044DAA0
cSimMan::~cSimMan()
{
    sSimListener *listener, *next;

    for (listener = m_pFirst; listener != NULL; listener = next) {
        next = listener->pNext;
        delete listener;
    }
}

// Dromed.exe 0x0044DC70: a listener with a new ID goes to the front; one
// with an ID already listening fails.
HRESULT cSimMan::Listen(const sDispatchListenerDesc *desc)
{
    sSimListener *listener;

    for (listener = m_pFirst; listener != NULL; listener = listener->pNext) {
        if (IsEqualGUID(listener->desc.pID, desc->pID))
            return E_FAIL;
    }
    listener = new sSimListener;
    listener->desc = *desc;
    listener->pPrev = NULL;
    listener->pNext = m_pFirst;
    if (m_pFirst == NULL)
        m_pLast = listener;
    else
        m_pFirst->pPrev = listener;
    m_pFirst = listener;
    ++m_nListeners;
    return S_OK;
}

// Dromed.exe 0x0044DD70: S_FALSE when the ID does not listen.
HRESULT cSimMan::Unlisten(const GUID *id)
{
    sSimListener *listener;

    for (listener = m_pFirst; listener != NULL; listener = listener->pNext) {
        if (!IsEqualGUID(listener->desc.pID, id))
            continue;
        if (listener->pPrev == NULL)
            m_pFirst = listener->pNext;
        else
            listener->pPrev->pNext = listener->pNext;
        if (listener->pNext == NULL)
            m_pLast = listener->pPrev;
        else
            listener->pNext->pPrev = listener->pPrev;
        delete listener;
        --m_nListeners;
        return S_OK;
    }
    return S_FALSE;
}

// Dromed.exe 0x0044D6A0 (twice inlined there): a start or resume begins
// the scripts, a stop or suspend ends them; only a start or stop sends
// the "Sim" message to each concrete object (starting TRUE on the start).
static void SimTellScripts(ulong kind)
{
    IObjectSystem *objSys = AppGetObj(IObjectSystem);
    IScriptMan *scriptMan = AppGetObj(IScriptMan);
    BOOL starting = kind == kSimInit || kind == kSimResume;
    IObjectQuery *query;

    if (starting)
        scriptMan->BeginScripts();
    if (kind == kSimInit || kind == kSimTerm) {
        for (query = objSys->Iter(kObjectConcrete); !query->Done(); query->Next()) {
            sSimMsg msg(query->Object(), starting);

            scriptMan->SendMessage(&msg, NULL);
        }
        SafeRelease(query);
    }
    if (!starting)
        scriptMan->EndScripts();
    SafeRelease(scriptMan);
    SafeRelease(objSys);
}

// Dromed.exe 0x0044D6A0: the scripts hear a start or resume before the
// listeners, a stop or suspend after them.
HRESULT cSimMan::SendMsg(const sDispatchMsg *msg)
{
    sSimListener *listener, *next;

    if (msg == NULL || msg->kind == 0)
        CriticalMsg("msg != NULL && msg->kind != 0", "r:\\prj\\cam\\src\\sim\\simman.cpp", 0x36);
    m_LastMsg = msg->kind;
    if (msg->kind == kSimInit || msg->kind == kSimResume)
        SimTellScripts(msg->kind);
    for (listener = m_pFirst; listener != NULL; listener = next) {
        next = listener->pNext;
        if (msg->kind & listener->desc.interests)
            listener->desc.func(msg, &listener->desc);
    }
    if (msg->kind == kSimTerm || msg->kind == kSimSuspend)
        SimTellScripts(msg->kind);
    return S_OK;
}

HRESULT cSimMan::Send(ulong kind)
{
    sDispatchMsg msg;

    msg.kind = kind;
    msg.data = 0;
    return SendMsg(&msg);
}

// Dromed.exe 0x0044D9C0: a stopped (or never started) sim starts, a
// suspended one resumes; a running one fails.
HRESULT cSimMan::StartSim()
{
    if (m_LastMsg == 0)
        return Send(kSimInit);
    if (m_LastMsg != kSimSuspend)
        return E_FAIL;
    return Send(kSimResume);
}

// Dromed.exe 0x0044DA10
HRESULT cSimMan::SuspendSim()
{
    if (m_LastMsg & (kSimInit | kSimResume))
        return Send(kSimSuspend);
    return S_FALSE;
}

// Dromed.exe 0x0044DA50
HRESULT cSimMan::StopSim()
{
    if (m_LastMsg != kSimTerm && m_LastMsg != 0)
        return Send(kSimTerm);
    return S_FALSE;
}

// Dromed.exe 0x0044DA90
ulong cSimMan::LastMsg()
{
    return m_LastMsg;
}

static const TagFileTag kSimManTag = { "SIM_MAN" };
// 1.0 (miss1.mis)
static const TagVersion kSimManVersion = { 1, 0 };

// Dromed.exe 0x0044D570: a reset forgets the last message; a mission load
// reads it (SIM_MAN, a little-endian long: 0 in the shipped missions).
HRESULT cSimMan::DatabaseMsg(ulong msg, ITagFile *file)
{
    TagVersion version = kSimManVersion;
    ulong kind = DB_MSG(msg);

    if (kind == kDatabaseReset) {
        m_LastMsg = 0;
    } else if ((kind == kDatabaseLoad || kind == kDatabaseSave) && (msg & kDBMission)) {
        if (file->OpenBlock(&kSimManTag, &version) >= 0) {
            if (file->OpenMode() == kTagOpenRead)
                m_LastMsg = (ulong)TagFileReadLE32(file);
            file->CloseBlock();
        }
    }
    return S_OK;
}

// Dromed.exe 0x0044D5F0
void SimManagerCreate(void)
{
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);

    new cSimMan(outer);
    SafeRelease(outer);
}

// Dromed.exe 0x0044DB80: the factory returns the sPersistent part.
static sPersistent *g_PersistFactorysSimMsg()
{
    return new sSimMsg(0, TRUE);
}

static sPersistReg g_PersistRegsSimMsg(g_PersistFactorysSimMsg, "sSimMsg");

// Dromed.exe 0x0044DBF0
const char *sSimMsg::GetName()
{
    return "sSimMsg";
}

// Dromed.exe 0x0044DC00
BOOL sSimMsg::Persistence()
{
    if (!sScrMsg::Persistence() || PersistentVersion(kSimMsgVer) != kSimMsgVer)
        return FALSE;
    Persistent(starting);
    return TRUE;
}
