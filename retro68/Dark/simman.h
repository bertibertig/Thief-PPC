// Thief PPC: src\sim\simman.h: the sim manager's interface (slot order of
// cSimMan in Dromed.exe: the cDispatch slots, then 0x18 StartSim,
// 0x1C SuspendSim, 0x20 StopSim, 0x24 LastMsg, 0x28 DatabaseMsg). The sim
// manager itself (simman.cpp, SimManagerCreate 0x0044D5F0) comes with
// critical-path step 2; until then nothing puts it in the aggregate.
#ifndef SIMMAN_H
#define SIMMAN_H

#include "comtools.h"

DECLARE_LG_GUID(IID_ISimManager);

struct sDispatchListenerDesc;
struct sDispatchMsg;

struct ISimManager : public IUnknown {
    virtual HRESULT Listen(const sDispatchListenerDesc *desc) = 0;
    virtual HRESULT Unlisten(const GUID *id) = 0;
    virtual HRESULT SendMsg(const sDispatchMsg *msg) = 0;
    virtual HRESULT StartSim() = 0;
    virtual HRESULT SuspendSim() = 0;
    virtual HRESULT StopSim() = 0;
    virtual ulong LastMsg() = 0;
    virtual HRESULT DatabaseMsg(ulong msg, struct ITagFile *file) = 0;
};

#endif
