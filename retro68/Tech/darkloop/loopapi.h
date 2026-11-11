// Thief PPC: x:\prj\tech\h\loopapi.h: the interfaces of the loop
// dispatcher (darkloop). Method order is the vtable order of Dromed.exe
// 1.37 (slots from 0x0C after IUnknown).
#ifndef LOOPAPI_H
#define LOOPAPI_H

#include "looptype.h"

DECLARE_LG_GUID(IID_ILoopClient);
DECLARE_LG_GUID(IID_ILoopClientFactory);
DECLARE_LG_GUID(IID_ILoopMode);
DECLARE_LG_GUID(IID_ILoopDispatch);
DECLARE_LG_GUID(IID_ILoopManager);
DECLARE_LG_GUID(IID_ILoop);

struct ILoopClient : public IUnknown {
    virtual short GetVersion() = 0;
    virtual const sLoopClientDesc *GetDescription() = 0;
    virtual eLoopMessageResult ReceiveMessage(eLoopMessage message, tLoopMessageData data) = 0;
};

struct ILoopClientFactory : public IUnknown {
    virtual short GetVersion() = 0;
    // A new NULL-terminated array (free with free()).
    virtual tLoopClientID **QuerySupport() = 0;
    virtual int DoesSupport(tLoopClientID *id) = 0;
    virtual HRESULT GetClient(tLoopClientID *id, tLoopClientData data, ILoopClient **ppClient) = 0;
};

struct ILoopDispatch;

struct ILoopMode : public IUnknown {
    virtual const sLoopModeName *GetName() = 0;
    virtual HRESULT CreateDispatch(sLoopModeInitParmList init, ILoopDispatch **ppDispatch) = 0;
    virtual HRESULT CreatePartialDispatch(sLoopModeInitParmList init, tLoopMessageSet messages,
                                          ILoopDispatch **ppDispatch) = 0;
    virtual const sLoopModeDesc *Describe() = 0;
};

struct ILoopDispatch : public IUnknown {
    virtual HRESULT SendMessage(eLoopMessage message, tLoopMessageData data, int flags) = 0;
    virtual HRESULT SendSimpleMessage(eLoopMessage message) = 0;
    virtual HRESULT PostMessage(eLoopMessage message, tLoopMessageData data, int flags) = 0;
    virtual HRESULT PostSimpleMessage(eLoopMessage message) = 0;
    virtual HRESULT ProcessQueue() = 0;
    virtual const sLoopModeName *Describe(sLoopModeInitParmList *pInit) = 0;
    virtual void SetDiagnostics(uint flags, tLoopMessageSet messages) = 0;
    virtual void GetDiagnostics(uint *pFlags, tLoopMessageSet *pMessages) = 0;
    virtual void SetProfile(tLoopMessageSet messages, tLoopClientID *id) = 0;
    virtual void GetProfile(tLoopMessageSet *pMessages, tLoopClientID **pID) = 0;
    virtual void ClearTimers() = 0;
    virtual void DumpTimerInfo() = 0;
};

struct ILoopManager : public IUnknown {
    virtual HRESULT AddClient(ILoopClient *client, tLoopClientCookie *pCookie) = 0;
    virtual HRESULT RemoveClient(tLoopClientCookie cookie) = 0;
    virtual HRESULT AddClientFactory(ILoopClientFactory *factory, tLoopClientCookie *pCookie) = 0;
    virtual HRESULT RemoveClientFactory(tLoopClientCookie cookie) = 0;
    virtual HRESULT GetClient(tLoopClientID *id, tLoopClientData data, ILoopClient **ppClient) = 0;
    virtual HRESULT AddMode(const sLoopModeDesc *desc) = 0;
    virtual ILoopMode *GetMode(tLoopModeID *id) = 0; // AddRef'd
    virtual HRESULT RemoveMode(tLoopModeID *id) = 0;
    virtual HRESULT SetBaseMode(tLoopModeID *id) = 0;
    virtual ILoopMode *GetBaseMode() = 0; // AddRef'd
};

struct ILoop : public IUnknown {
    virtual int Go(sLoopInstantiator *loop) = 0;
    virtual HRESULT EndAllModes(int goReturn) = 0;
    virtual HRESULT Terminate() = 0;
    virtual const sLoopFrameInfo *GetFrameInfo() = 0;
    virtual HRESULT ChangeMode(eLoopModeChangeKind kind, sLoopInstantiator *loop) = 0;
    virtual HRESULT EndMode(int goReturn) = 0;
    virtual ILoopMode *GetCurrentMode() = 0; // AddRef'd
    virtual ILoopDispatch *GetCurrentDispatch() = 0; // not AddRef'd
    virtual void Pause(int fPause) = 0;
    virtual int IsPaused() = 0;
    virtual HRESULT ChangeMinorMode(int minorMode) = 0;
    virtual int GetMinorMode() = 0;
    virtual HRESULT SendMessage(eLoopMessage message, tLoopMessageData data, int flags) = 0;
    virtual HRESULT SendSimpleMessage(eLoopMessage message) = 0;
    virtual HRESULT PostMessage(eLoopMessage message, tLoopMessageData data, int flags) = 0;
    virtual HRESULT PostSimpleMessage(eLoopMessage message) = 0;
    virtual HRESULT ProcessQueue() = 0;
    virtual void SetDiagnostics(uint flags, tLoopMessageSet messages) = 0;
    virtual void GetDiagnostics(uint *pFlags, tLoopMessageSet *pMessages) = 0;
    virtual void SetProfile(tLoopMessageSet messages, tLoopClientID *id) = 0;
    virtual void GetProfile(tLoopMessageSet *pMessages, tLoopClientID **pID) = 0;
};

// loopman.cpp: the loop manager (ILoopManager and ILoop) as a member of
// the aggregate outer.
HRESULT LoopManagerCreate(REFIID id, ILoopManager **ppManager, IUnknown *outer, uint maxModes);
const char *LoopGetMessageName(eLoopMessage message);

// loopfact.cpp: a factory for a NULL-terminated list of descriptions.
ILoopClientFactory *CreateLoopFactory(const sLoopClientDesc **descs);

// gloopcli.cpp: a client that hands its messages to a function.
typedef eLoopMessageResult (*tLoopClientReceiveMessageFunc)(void *context, eLoopMessage message,
                                                             tLoopMessageData data);
ILoopClient *CreateSimpleLoopClient(tLoopClientReceiveMessageFunc func, void *context,
                                    const sLoopClientDesc *desc);

#endif
