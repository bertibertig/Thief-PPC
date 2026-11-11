// Thief PPC: x:\prj\tech\libsrc\darkloop\loopman.cpp: the loop manager
// (ILoopManager: clients, factories and modes) and the loop itself
// (ILoop: Go runs the frames of the current mode; mode changes requested
// during a frame take effect after it). Both are members of the
// application aggregate (0x98 bytes in the original, the loop at +0x14).

#include "loopapi.h"
#include "loopfact.h"
#include "loopmode.h"
#include "aggmemb.h"
#include "appagg.h"
#include "gshelapi.h"
#include "interset.h"
#include "timer.h"

// The port's own IDs (comtools.h).
DEFINE_LG_GUID(IID_ILoopClient, 0x100);
DEFINE_LG_GUID(IID_ILoopClientFactory, 0x101);
DEFINE_LG_GUID(IID_ILoopMode, 0x102);
DEFINE_LG_GUID(IID_ILoopDispatch, 0x103);
DEFINE_LG_GUID(IID_ILoopManager, 0x104);
DEFINE_LG_GUID(IID_ILoop, 0x105);
// Here until the game shell (wgshell.cpp) is reconstructed.
DEFINE_LG_GUID(IID_IGameShell, 0x110);

static const char kFile[] = "x:\\prj\\tech\\libsrc\\darkloop\\loopman.cpp";

// cLoop state bits (+0x0C).
enum {
    kLoopRunning = 0x01,
    kLoopPaused = 0x02,
    kLoopPauseRequest = 0x04,
    kLoopUnpauseRequest = 0x08,
    kLoopMinorChange = 0x10,
    kLoopModeChange = 0x20,
    kLoopPushMode = 0x40,  // the current mode is suspended, not ended
    kLoopResumeMode = 0x80 // the next dispatcher comes from the stack
};

// A suspended mode: its dispatcher and frame (5 dwords).
struct sModeData {
    ILoopDispatch *dispatch;
    sLoopFrameInfo frame;
};

// The stack of suspended modes, a dlist used at its front.
class cLoopModeStack {
public:
    cLoopModeStack() : m_pFirst(NULL) {}
    ~cLoopModeStack()
    {
        while (m_pFirst != NULL)
            Pop();
    }

    // Dromed.exe 0x00619970
    void Push(const sModeData &data)
    {
        sNode *node = new sNode;

        node->data = data;
        node->next = m_pFirst;
        m_pFirst = node;
    }

    // Inline in the callers: all zero when empty.
    sModeData Pop()
    {
        sModeData data;
        sNode *node = m_pFirst;

        if (node == NULL) {
            memset(&data, 0, sizeof(data));
            return data;
        }
        data = node->data;
        m_pFirst = node->next;
        delete node;
        return data;
    }

private:
    struct sNode {
        sNode *next;
        sModeData data;
    };
    sNode *m_pFirst;
};

class cLoopManager;

class cLoop : public ILoop {
public:
    cLoop(IUnknown *outer, cLoopManager *manager);
    virtual ~cLoop();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual int Go(sLoopInstantiator *loop);
    virtual HRESULT EndAllModes(int goReturn);
    virtual HRESULT Terminate();
    virtual const sLoopFrameInfo *GetFrameInfo() { return &m_Frame; }
    virtual HRESULT ChangeMode(eLoopModeChangeKind kind, sLoopInstantiator *loop);
    virtual HRESULT EndMode(int goReturn);
    virtual ILoopMode *GetCurrentMode();
    virtual ILoopDispatch *GetCurrentDispatch() { return m_pCurrent; }
    virtual void Pause(int fPause);
    virtual int IsPaused() { return (m_fState & kLoopPaused) != 0; }
    virtual HRESULT ChangeMinorMode(int minorMode);
    virtual int GetMinorMode() { return m_Frame.fMinorMode; }
    virtual HRESULT SendMessage(eLoopMessage message, tLoopMessageData data, int flags);
    virtual HRESULT SendSimpleMessage(eLoopMessage message);
    virtual HRESULT PostMessage(eLoopMessage message, tLoopMessageData data, int flags);
    virtual HRESULT PostSimpleMessage(eLoopMessage message);
    virtual HRESULT ProcessQueue();
    virtual void SetDiagnostics(uint flags, tLoopMessageSet messages);
    virtual void GetDiagnostics(uint *pFlags, tLoopMessageSet *pMessages);
    virtual void SetProfile(tLoopMessageSet messages, tLoopClientID *id);
    virtual void GetProfile(tLoopMessageSet *pMessages, tLoopClientID **pID);

    static void OnExit();

private:
    void ExitTransition(ILoopDispatch *dispatch, int minorMode, sLoopTransition *trans);

    static cLoop *gm_pLoop;

    IUnknown *m_pOuter;                     // +0x04
    ILoopDispatch *m_pCurrent;              // +0x08
    uint m_fState;                          // +0x0C
    sLoopFrameInfo m_Frame;                 // +0x10
    int m_NewMinorMode;                     // +0x20
    int m_GoReturn;                         // +0x24
    cLoopManager *m_pManager;               // +0x28
    cLoopModeStack *m_pStack;               // +0x2C
    ILoopDispatch *m_pNext;                 // +0x30
    uint m_fDiagnostics;                    // +0x34, while no mode runs
    tLoopMessageSet m_DiagnosticMessages;   // +0x38
    tLoopMessageSet m_ProfileMessages;      // +0x3C
    tLoopClientID *m_pProfileClient;        // +0x40
};

cLoop *cLoop::gm_pLoop;

class cLoopManager : public ILoopManager {
public:
    cLoopManager(IUnknown *outer, uint maxModes);
    virtual ~cLoopManager() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual HRESULT AddClient(ILoopClient *client, tLoopClientCookie *pCookie);
    virtual HRESULT RemoveClient(tLoopClientCookie cookie);
    virtual HRESULT AddClientFactory(ILoopClientFactory *factory, tLoopClientCookie *pCookie);
    virtual HRESULT RemoveClientFactory(tLoopClientCookie cookie);
    virtual HRESULT GetClient(tLoopClientID *id, tLoopClientData data, ILoopClient **ppClient);
    virtual HRESULT AddMode(const sLoopModeDesc *desc);
    virtual ILoopMode *GetMode(tLoopModeID *id);
    virtual HRESULT RemoveMode(tLoopModeID *id);
    virtual HRESULT SetBaseMode(tLoopModeID *id);
    virtual ILoopMode *GetBaseMode();

private:
    HRESULT End();

    // The aggregate member control (cComplexAggregateControl at +0x08).
    static HRESULT ControlEnd(void *manager) { return ((cLoopManager *)manager)->End(); }
    static HRESULT ControlRelease(void *manager)
    {
        delete (cLoopManager *)manager;
        return S_OK;
    }

    IUnknown *m_pOuter;            // +0x04
    cLoop m_Loop;                  // +0x14
    uint m_nMaxModes;              // +0x58
    cLoopClientFactory m_Factory;  // +0x5C
    cInterfaceTable m_Modes;       // +0x80
    tLoopModeID *m_pBaseModeID;    // +0x94
};

// Dromed.exe 0x00618E70
HRESULT LoopManagerCreate(REFIID id, ILoopManager **ppManager, IUnknown *outer, uint maxModes)
{
    cLoopManager *manager = new cLoopManager(outer, maxModes);

    if (ppManager != NULL)
        *ppManager = manager;
    return manager != NULL ? S_OK : E_FAIL;
}

// Dromed.exe 0x00618EC0: by the lowest bit of the message.
const char *LoopGetMessageName(eLoopMessage message)
{
    static const char *const kNames[] = {
        "kMsgNull", "kMsgStart", "kMsgEnd", "kMsgExit", "kMsgStartBlock", "kMsgBlocked", "kMsgEndBlock",
        "kMsgBeginFrame", "kMsgNormalFrame", "kMsgPauseFrame", "kMsgEndFrame", "kMsgFrameReserved1",
        "kMsgFrameReserved2", "kMsgEnterMode", "kMsgSuspendMode", "kMsgResumeMode", "kMsgExitMode",
        "kMsgMinorModeChange", "kMsgModeReserved2", "kMsgModeReserved3", "kMsgLoad", "kMsgSave",
        "kMsgUserReserved1", "kMsgUserReserved2", "kMsgUserReserved3", "kMsgApp1", "kMsgApp2", "kMsgApp3",
        "kMsgApp4", "kMsgApp5", "kMsgApp6", "kMsgApp7", "kMsgApp8"
    };
    uint bit = 1, index = 1;

    while ((message & bit) == 0 && bit != 0) {
        ++index;
        bit <<= 1;
    }
    if (index == 33)
        index = 0;
    return kNames[index];
}

// Dromed.exe 0x00618F40: adds ILoopManager (with the control, priority
// 0xFFF) and ILoop to the aggregate.
cLoopManager::cLoopManager(IUnknown *outer, uint maxModes)
    : m_pOuter(outer), m_Loop(outer, this), m_nMaxModes(maxModes), m_pBaseModeID(NULL)
{
    sAggAddInfo infos[2];

    if (outer != NULL) {
        infos[0].pID = &IID_ILoopManager;
        infos[0].pszName = "IID_ILoopManager";
        infos[0].pAggregated = this;
        infos[0].pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, NULL, ControlEnd, NULL);
        infos[0].controlPriority = 0xFFF;
        infos[0].pControlConstraints = NULL;
        infos[1].pID = &IID_ILoop;
        infos[1].pszName = "IID_ILoop";
        infos[1].pAggregated = &m_Loop;
        infos[1].pControl = NULL;
        infos[1].controlPriority = 0;
        infos[1].pControlConstraints = NULL;
        AddToAggregate(outer, infos, 2);
        infos[0].pControl->Release();
    }
}

// Dromed.exe 0x006190F0: the client is registered by its description
// (the description's factory type decides how it is made).
HRESULT cLoopManager::AddClient(ILoopClient *client, tLoopClientCookie *pCookie)
{
    const sLoopClientDesc *desc = client->GetDescription();

    if (m_Factory.DoesSupport(desc->pID))
        CriticalMsg("Double add of loop client", kFile, 0x92);
    *pCookie = (tLoopClientCookie)desc->pID;
    return m_Factory.AddClient(desc);
}

// Dromed.exe 0x00619140
HRESULT cLoopManager::RemoveClient(tLoopClientCookie cookie)
{
    return m_Factory.RemoveClient((tLoopClientID *)cookie);
}

// Dromed.exe 0x00619160
HRESULT cLoopManager::AddClientFactory(ILoopClientFactory *factory, tLoopClientCookie *pCookie)
{
    *pCookie = (tLoopClientCookie)factory;
    return m_Factory.AddInnerFactory(factory);
}

// Dromed.exe 0x00619180
HRESULT cLoopManager::RemoveClientFactory(tLoopClientCookie cookie)
{
    return m_Factory.RemoveInnerFactory((ILoopClientFactory *)cookie);
}

// Dromed.exe 0x006191A0
HRESULT cLoopManager::GetClient(tLoopClientID *id, tLoopClientData data, ILoopClient **ppClient)
{
    return m_Factory.GetClient(id, data, ppClient);
}

// Dromed.exe 0x006191C0
HRESULT cLoopManager::AddMode(const sLoopModeDesc *desc)
{
    ILoopMode *mode = LoopModeCreate(desc);
    cInterfaceInfo *info;

    if (mode == NULL) {
        CriticalMsg("Failed to create loop mode", kFile, 0xC9);
        return E_FAIL;
    }
    info = new cInterfaceInfo;
    info->pID = desc->name.pID;
    info->pUnknown = mode;
    m_Modes.Insert(info);
    return S_OK;
}

// Dromed.exe 0x00619250
ILoopMode *cLoopManager::GetMode(tLoopModeID *id)
{
    cInterfaceInfo *info = m_Modes.Search(id);
    ILoopMode *mode;

    if (info == NULL || info->pUnknown == NULL)
        return NULL;
    info->pUnknown->QueryInterface(&IID_ILoopMode, (void **)&mode);
    return mode;
}

// Dromed.exe 0x006192D0
HRESULT cLoopManager::RemoveMode(tLoopModeID *id)
{
    cInterfaceInfo *info = m_Modes.Search(id);

    if (info == NULL) {
        CriticalMsg("Attempted to remove mode that was never added", kFile, 0xED);
        return E_FAIL;
    }
    m_Modes.RemoveByKey(info->pID);
    SafeRelease(info->pUnknown);
    delete info;
    return S_OK;
}

// Dromed.exe 0x00619430
HRESULT cLoopManager::SetBaseMode(tLoopModeID *id)
{
    if (m_Modes.Search(id) != NULL) {
        m_pBaseModeID = id;
        return S_OK;
    }
    CriticalMsg("Attempted to set a base mode that was never added", kFile, 0x102);
    m_pBaseModeID = NULL;
    return E_FAIL;
}

// Dromed.exe 0x006194D0
ILoopMode *cLoopManager::GetBaseMode()
{
    if (m_pBaseModeID == NULL)
        return NULL;
    return GetMode(m_pBaseModeID);
}

// Dromed.exe 0x006194F0 (the control's End, 0x00618EF0)
HRESULT cLoopManager::End()
{
    m_Factory.ReleaseAll();
    m_Modes.ReleaseAll(TRUE);
    return S_OK;
}

cLoop::cLoop(IUnknown *outer, cLoopManager *manager)
    : m_pOuter(outer), m_pCurrent(NULL), m_fState(0), m_NewMinorMode(0), m_GoReturn(0), m_pManager(manager),
      m_pStack(new cLoopModeStack), m_pNext(NULL), m_fDiagnostics(0), m_DiagnosticMessages(0),
      m_ProfileMessages(0), m_pProfileClient(NULL)
{
    memset(&m_Frame, 0, sizeof(m_Frame));
    gm_pLoop = this;
}

// Dromed.exe 0x00619510
cLoop::~cLoop()
{
    delete m_pStack;
    if (m_pCurrent != NULL)
        CriticalMsg("Expected exit of loop manager before destruction!", kFile, 0x138);
    // The port's: 1.37 leaves the pointer for OnExit to read after the
    // aggregate is gone.
    if (gm_pLoop == this)
        gm_pLoop = NULL;
}

// The transition of a mode that ends without a successor.
void cLoop::ExitTransition(ILoopDispatch *dispatch, int minorMode, sLoopTransition *trans)
{
    memset(trans, 0, sizeof(*trans));
    trans->from.pID = dispatch->Describe(&trans->from.init)->pID;
    trans->from.minorMode = minorMode;
    trans->to.pID = &GUID_NULL;
}

// Dromed.exe 0x00619570: runs a mode until EndMode/EndAllModes; Go nests
// (the current mode and its stack are kept and restored). Each frame:
// BeginFrame, the normal or pause frame, the queue, EndFrame (reverse).
// Mode changes requested during the frame happen after it: the old mode
// gets kMsgExitMode (or kMsgSuspendMode when pushed), the new one
// kMsgEnterMode (or kMsgResumeMode) at the start of the next frame.
int cLoop::Go(sLoopInstantiator *loop)
{
    static int fAtExit = FALSE;
    sLoopTransition trans;
    sModeData saved;
    cLoopModeStack *outerStack;
    ILoopMode *mode;
    IGameShell *shell;
    eLoopMessage frameMessage = kMsgNormalFrame, message;
    ulong now;

    memset(&trans, 0, sizeof(trans));
    trans.from.pID = &GUID_NULL;
    trans.to = *loop;
    saved.dispatch = m_pCurrent;
    saved.frame = m_Frame;
    m_pStack->Push(saved);
    outerStack = m_pStack;
    m_pStack = new cLoopModeStack;

    mode = m_pManager->GetMode(loop->pID);
    if (mode == NULL) {
        CriticalMsg("Attempted to \"go\" on mode that was never added", kFile, 0x167);
        return E_FAIL;
    }
    mode->CreateDispatch(loop->init, &m_pNext);
    mode->Release();
    if (!fAtExit) {
        atexit(OnExit);
        fAtExit = TRUE;
    }
    m_NewMinorMode = loop->minorMode;
    m_fState |= kLoopMinorChange;
    shell = AppGetObj(IGameShell);
    m_fState |= kLoopRunning | kLoopModeChange;
    m_Frame.nTicks = tm_get_millisec();
    m_Frame.dTicks = 0;

    while (m_fState & kLoopRunning) {
        if (m_fState & kLoopModeChange) {
            if (m_fState & kLoopResumeMode) {
                message = kMsgResumeMode;
            } else {
                message = kMsgEnterMode;
                m_pNext->ProcessQueue();
            }
            m_pCurrent = m_pNext;
            m_pNext = NULL;
            m_pCurrent->SetDiagnostics(m_fDiagnostics, m_DiagnosticMessages);
            m_pCurrent->SetProfile(m_ProfileMessages, m_pProfileClient);
            m_pCurrent->SendMessage(message, (tLoopMessageData)&trans, kDispatchForward);
            m_fState &= ~(kLoopModeChange | kLoopPushMode | kLoopResumeMode);
        }
        if (m_fState & kLoopMinorChange) {
            m_Frame.fMinorMode = m_NewMinorMode;
            m_pCurrent->SendMessage(kMsgMinorModeChange, (tLoopMessageData)(long)m_NewMinorMode, kDispatchForward);
            m_fState &= ~kLoopMinorChange;
        }

        if (shell != NULL)
            shell->BeginFrame();
        m_pCurrent->SendMessage(kMsgBeginFrame, (tLoopMessageData)&m_Frame, kDispatchForward);
        if (shell != NULL)
            shell->PumpEvents(kPumpAll);
        m_pCurrent->SendMessage(frameMessage, (tLoopMessageData)&m_Frame, kDispatchForward);
        if (shell != NULL)
            shell->PumpEvents(kPumpAll);
        m_pCurrent->ProcessQueue();
        m_pCurrent->SendMessage(kMsgEndFrame, (tLoopMessageData)&m_Frame, kDispatchReverse);
        if (shell != NULL)
            shell->EndFrame();
        ++m_Frame.nCount;
        now = tm_get_millisec();
        m_Frame.dTicks = now - m_Frame.nTicks;
        m_Frame.nTicks = now;

        // 1.37 sets the paused bit on unpausing too (0x006197C8), so
        // IsPaused stays TRUE once a pause was requested.
        if (m_fState & (kLoopPauseRequest | kLoopUnpauseRequest)) {
            frameMessage = (m_fState & kLoopPauseRequest) ? kMsgPauseFrame : kMsgNormalFrame;
            m_fState = (m_fState & ~(kLoopPauseRequest | kLoopUnpauseRequest)) | kLoopPaused;
        }

        if ((m_fState & kLoopModeChange) || !(m_fState & kLoopRunning)) {
            message = (m_fState & kLoopPushMode) ? kMsgSuspendMode : kMsgExitMode;
            trans.from.pID = m_pCurrent->Describe(&trans.from.init)->pID;
            trans.from.minorMode = m_Frame.fMinorMode;
            if (m_pNext != NULL) {
                trans.to.pID = m_pNext->Describe(&trans.to.init)->pID;
                trans.to.minorMode = m_NewMinorMode;
            } else {
                trans.to.pID = &GUID_NULL;
            }
            m_pCurrent->SendMessage(message, (tLoopMessageData)&trans, kDispatchReverse);
            m_pCurrent->GetDiagnostics(&m_fDiagnostics, &m_DiagnosticMessages);
            m_pCurrent->GetProfile(&m_ProfileMessages, &m_pProfileClient);
            if (!(m_fState & kLoopPushMode))
                m_pCurrent->Release();
        }
    }

    delete m_pStack;
    m_pStack = outerStack;
    saved = m_pStack->Pop();
    m_pCurrent = saved.dispatch;
    m_Frame = saved.frame;
    if (shell != NULL)
        shell->Release();
    return m_GoReturn;
}

// Dromed.exe 0x006199F0: ends the suspended modes (kMsgExitMode, then
// released) and stops Go after the frame; the current mode is ended by Go.
HRESULT cLoop::EndAllModes(int goReturn)
{
    sLoopTransition trans;
    sModeData mode;

    if (m_pCurrent == NULL)
        return S_FALSE;
    m_GoReturn = goReturn;
    for (mode = m_pStack->Pop(); mode.dispatch != NULL; mode = m_pStack->Pop()) {
        ExitTransition(mode.dispatch, mode.frame.fMinorMode, &trans);
        mode.dispatch->SendMessage(kMsgExitMode, (tLoopMessageData)&trans, kDispatchReverse);
        mode.dispatch->Release();
    }
    m_fState &= ~kLoopRunning;
    return S_OK;
}

// Dromed.exe 0x00619BB0: ends the current mode outside Go. EndAllModes
// then finds no current mode and does nothing.
HRESULT cLoop::Terminate()
{
    sLoopTransition trans;

    if (m_pCurrent != NULL) {
        ExitTransition(m_pCurrent, m_Frame.fMinorMode, &trans);
        m_pCurrent->SendMessage(kMsgExitMode, (tLoopMessageData)&trans, kDispatchReverse);
        SafeRelease(m_pCurrent);
        EndAllModes(0);
    }
    return S_OK;
}

// Dromed.exe 0x00619C30: takes effect after the frame. Push suspends the
// current mode, Switch ends it, UnwindTo ends the suspended modes down to
// the one of the ID, which resumes (a new one is made when none matches).
// A change already pending is replaced.
HRESULT cLoop::ChangeMode(eLoopModeChangeKind kind, sLoopInstantiator *loop)
{
    ILoopMode *mode;
    ILoopDispatch *next = NULL;
    sLoopTransition trans;
    sModeData suspended;
    tLoopModeID *id;

    if (m_pCurrent == NULL)
        CriticalMsg("Changing modes outside GO", kFile, 0x266);
    // The mode is not released (as in 1.37).
    mode = m_pManager->GetMode(loop->pID);
    if (mode == NULL)
        CriticalMsg("Change to unknown loopmode", kFile, 0x269);

    // The port checks m_pNext: 1.37 would crash on a pending end.
    if ((m_fState & kLoopModeChange) && m_pNext != NULL && IsEqualGUID(loop->pID, m_pNext->Describe(NULL)->pID))
        return S_FALSE;
    if (kind == kLoopModePush && (m_fState & (kLoopModeChange | kLoopResumeMode)) == (kLoopModeChange | kLoopResumeMode))
        return E_FAIL;
    if (m_fState & kLoopModeChange) {
        if (m_fState & kLoopPushMode) {
            m_pStack->Pop();
            m_fState &= ~kLoopPushMode;
        }
        SafeRelease(m_pNext);
    }

    if (kind == kLoopModeUnwindTo) {
        id = mode->GetName()->pID;
        for (suspended = m_pStack->Pop(); suspended.dispatch != NULL; suspended = m_pStack->Pop()) {
            memset(&trans, 0, sizeof(trans));
            trans.from.pID = suspended.dispatch->Describe(&trans.from.init)->pID;
            if (IsEqualGUID(trans.from.pID, id)) {
                m_NewMinorMode = suspended.frame.fMinorMode;
                m_fState |= kLoopResumeMode;
                next = suspended.dispatch;
                break;
            }
            trans.from.minorMode = suspended.frame.fMinorMode;
            trans.to.pID = id;
            suspended.dispatch->SendMessage(kMsgExitMode, (tLoopMessageData)&trans, kDispatchReverse);
            suspended.dispatch->Release();
        }
    }

    if (next == NULL) {
        mode->CreateDispatch(loop->init, &next);
        m_NewMinorMode = loop->minorMode;
    }
    m_pNext = next;
    m_fState |= kLoopUnpauseRequest | kLoopMinorChange | kLoopModeChange;
    if (kind == kLoopModePush) {
        suspended.dispatch = m_pCurrent;
        suspended.frame = m_Frame;
        m_pStack->Push(suspended);
        m_fState |= kLoopPushMode;
    }
    return S_OK;
}

// Dromed.exe 0x00619F40: resumes the suspended mode, or ends Go when
// there is none.
HRESULT cLoop::EndMode(int goReturn)
{
    sModeData mode;

    if (m_pCurrent == NULL)
        CriticalMsg("No loop mode to end!", kFile, 0x2BE);
    m_GoReturn = goReturn;
    mode = m_pStack->Pop();
    if (mode.dispatch == NULL) {
        m_pNext = NULL;
        m_fState = (m_fState & ~kLoopRunning) | kLoopModeChange;
    } else {
        m_pNext = mode.dispatch;
        m_NewMinorMode = mode.frame.fMinorMode;
        m_fState |= kLoopResumeMode | kLoopModeChange | kLoopMinorChange;
    }
    return S_OK;
}

// Dromed.exe 0x00619550
ILoopMode *cLoop::GetCurrentMode()
{
    if (m_pCurrent == NULL)
        return NULL;
    return m_pManager->GetMode(m_pCurrent->Describe(NULL)->pID);
}

// Dromed.exe 0x0061A030: takes effect after the frame.
void cLoop::Pause(int fPause)
{
    if (fPause) {
        if (!(m_fState & kLoopPaused))
            m_fState |= kLoopPauseRequest;
    } else if (m_fState & kLoopPaused) {
        m_fState |= kLoopUnpauseRequest;
    }
}

// Dromed.exe 0x0061A080
HRESULT cLoop::ChangeMinorMode(int minorMode)
{
    if (minorMode == m_Frame.fMinorMode)
        return S_FALSE;
    m_NewMinorMode = minorMode;
    m_fState |= kLoopMinorChange;
    return S_OK;
}

// Dromed.exe 0x0061A0B0
HRESULT cLoop::SendMessage(eLoopMessage message, tLoopMessageData data, int flags)
{
    if (m_pCurrent != NULL)
        return m_pCurrent->SendMessage(message, data, flags);
    CriticalMsg("Cannot dispatch messages: no loop mode", kFile, 0x308);
    return E_FAIL;
}

// Dromed.exe 0x0061A100
HRESULT cLoop::SendSimpleMessage(eLoopMessage message)
{
    if (m_pCurrent != NULL)
        return m_pCurrent->SendSimpleMessage(message);
    CriticalMsg("Cannot dispatch messages: no loop mode", kFile, 0x311);
    return E_FAIL;
}

// Dromed.exe 0x0061A150
HRESULT cLoop::PostMessage(eLoopMessage message, tLoopMessageData data, int flags)
{
    if (m_pCurrent != NULL)
        return m_pCurrent->PostMessage(message, data, flags);
    CriticalMsg("Cannot dispatch messages: no loop mode", kFile, 0x31A);
    return E_FAIL;
}

// Dromed.exe 0x0061A1A0
HRESULT cLoop::PostSimpleMessage(eLoopMessage message)
{
    if (m_pCurrent != NULL)
        return m_pCurrent->PostSimpleMessage(message);
    CriticalMsg("Cannot dispatch messages: no loop mode", kFile, 0x323);
    return E_FAIL;
}

// Dromed.exe 0x0061A1F0
HRESULT cLoop::ProcessQueue()
{
    if (m_pCurrent != NULL)
        return m_pCurrent->ProcessQueue();
    CriticalMsg("Cannot dispatch messages: no loop mode", kFile, 0x32C);
    return E_FAIL;
}

// Dromed.exe 0x0061A230
void cLoop::SetDiagnostics(uint flags, tLoopMessageSet messages)
{
    if (m_pCurrent != NULL) {
        m_pCurrent->SetDiagnostics(flags, messages);
    } else {
        m_fDiagnostics = flags;
        m_DiagnosticMessages = messages;
    }
}

// Dromed.exe 0x0061A260
void cLoop::GetDiagnostics(uint *pFlags, tLoopMessageSet *pMessages)
{
    if (m_pCurrent != NULL) {
        m_pCurrent->GetDiagnostics(pFlags, pMessages);
    } else {
        *pFlags = m_fDiagnostics;
        *pMessages = m_DiagnosticMessages;
    }
}

// Dromed.exe 0x0061A2A0
void cLoop::SetProfile(tLoopMessageSet messages, tLoopClientID *id)
{
    if (m_pCurrent != NULL) {
        m_pCurrent->SetProfile(messages, id);
    } else {
        m_ProfileMessages = messages;
        m_pProfileClient = id;
    }
}

// Dromed.exe 0x0061A2D0
void cLoop::GetProfile(tLoopMessageSet *pMessages, tLoopClientID **pID)
{
    if (m_pCurrent != NULL) {
        m_pCurrent->GetProfile(pMessages, pID);
    } else {
        *pMessages = m_ProfileMessages;
        *pID = m_pProfileClient;
    }
}

// Dromed.exe 0x0061A310: atexit, so a dispatcher still running at exit
// gets its kMsgEnd.
void cLoop::OnExit()
{
    if (gm_pLoop != NULL && gm_pLoop->m_pCurrent != NULL) {
        gm_pLoop->m_pCurrent->Release();
        gm_pLoop->m_pCurrent = NULL;
    }
}
