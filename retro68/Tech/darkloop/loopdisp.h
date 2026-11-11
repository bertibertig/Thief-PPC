// Thief PPC: x:\prj\tech\libsrc\darkloop\loopdisp.h: the dispatcher of
// one running loop mode (0x2DC bytes in the original). It holds the
// mode's clients (and the base mode's), one list per message bit sorted
// by priority and constraints, and the queue of posted messages.
#ifndef LOOPDISP_H
#define LOOPDISP_H

#include "loopapi.h"
#include "loopque.h"
#include "pguidset.h"

// One client of the dispatcher (0x7C bytes in the original, with the
// timing data of the diagnostics). Starts with the priority-list head.
struct sClientInfo : public sPriGuidSetEntry {
    ILoopClient *pClient;     // +0x08
    tLoopMessageSet interests; // +0x1C
    char szName[64];           // +0x20
};

// The constraints collected per message while the clients are added.
typedef cDynArray<sAbsoluteConstraint> ConstraintTable;

class cLoopDispatch : public ILoopDispatch {
public:
    cLoopDispatch(ILoopMode *mode, sLoopModeInitParmList init, tLoopMessageSet messages);
    virtual ~cLoopDispatch();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

    virtual HRESULT SendMessage(eLoopMessage message, tLoopMessageData data, int flags);
    virtual HRESULT SendSimpleMessage(eLoopMessage message);
    virtual HRESULT PostMessage(eLoopMessage message, tLoopMessageData data, int flags);
    virtual HRESULT PostSimpleMessage(eLoopMessage message);
    virtual HRESULT ProcessQueue();
    virtual const sLoopModeName *Describe(sLoopModeInitParmList *pInit);
    virtual void SetDiagnostics(uint flags, tLoopMessageSet messages);
    virtual void GetDiagnostics(uint *pFlags, tLoopMessageSet *pMessages);
    virtual void SetProfile(tLoopMessageSet messages, tLoopClientID *id);
    virtual void GetProfile(tLoopMessageSet *pMessages, tLoopClientID **pID);
    virtual void ClearTimers() {}
    virtual void DumpTimerInfo() {}

private:
    void AddClientsFromMode(ILoopMode *mode, ConstraintTable *constraints);
    void SortClients(ConstraintTable *constraints);

    ulong m_nRefs;
    tLoopMessageSet m_Messages;                   // +0x08
    cLoopQueue m_Queue;                           // +0x0C
    cDynArray<sPriGuidSetEntry *> m_ClientsByMessage[kNumLoopMessages]; // +0x114
    ILoopMode *m_pMode;                           // +0x214, not AddRef'd
    cDynArray<sClientInfo *> m_Clients;           // +0x218
    uint m_fDiagnostics;                          // +0x220
    tLoopMessageSet m_DiagnosticMessages;         // +0x224
    tLoopMessageSet m_ProfileMessages;            // +0x228
    tLoopClientID *m_pProfileClient;              // +0x22C
    sLoopModeInitParm *m_pInit;                   // +0x2D8, a copy
};

#endif
