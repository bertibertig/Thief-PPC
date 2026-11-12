// Thief PPC: src\sim\simman.h: the sim manager (simman.cpp), the
// dispatcher of the sim's start, stop, suspend and resume. Slot order of
// cSimMan in Dromed.exe: the cDispatch slots, then 0x18 StartSim,
// 0x1C SuspendSim, 0x20 StopSim, 0x24 LastMsg, 0x28 DatabaseMsg.
#ifndef SIMMAN_H
#define SIMMAN_H

#include "comtools.h"
#include "dispbase.h"

DECLARE_LG_GUID(IID_ISimManager);

struct ITagFile;

// The messages (simbase.h).
enum {
    kSimInit = 0x01,    // the sim starts
    kSimTerm = 0x02,    // the sim stops
    kSimSuspend = 0x04, // the game mode is left (a menu)
    kSimResume = 0x08   // and entered again
};

struct ISimManager : public IUnknown {
    virtual HRESULT Listen(const sDispatchListenerDesc *desc) = 0;
    virtual HRESULT Unlisten(const GUID *id) = 0;
    virtual HRESULT SendMsg(const sDispatchMsg *msg) = 0;
    virtual HRESULT StartSim() = 0;
    virtual HRESULT SuspendSim() = 0;
    virtual HRESULT StopSim() = 0;
    virtual ulong LastMsg() = 0;
    virtual HRESULT DatabaseMsg(ulong msg, ITagFile *file) = 0;
};

void SimManagerCreate(void);

#endif
