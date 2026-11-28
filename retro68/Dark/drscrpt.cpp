// Thief PPC: src\script\drscrpt.cpp (Dromed.exe module drscrpt.obj): the
// door message's names and persistence and the door script service
// (drscrpt.h), a static service registered with the script manager.

#include "drscrpt.h"

#include "doorphys.h"
#include "doorprop.h"

// LG's interface ID (0x00685040 in 1.37).
DEFINE_LG_GUID(IID_IDoorScriptService, 0xF6);

// The constructor's room_msg_names: the message per action.
static const char *const kDoorMsgNames[5] = { "DoorOpen", "DoorClose", "DoorOpening", "DoorClosing", "DoorHalt" };

// Inlined into SendDoorMessages (Dromed.exe 0x004B5EE0).
sDoorMsg::sDoorMsg(ObjID obj, eDoorAction action, eDoorAction prevAction)
    : sScrMsg(obj, kDoorMsgNames[action]), ActionType(action), PrevActionType(prevAction)
{
}

// Dromed.exe 0x004C9550
static sPersistent *g_PersistFactorysDoorMsg()
{
    return new sDoorMsg;
}

static sPersistReg g_PersistRegsDoorMsg(g_PersistFactorysDoorMsg, "sDoorMsg");

// Dromed.exe 0x004C95F0
const char *sDoorMsg::GetName()
{
    return "sDoorMsg";
}

// Dromed.exe 0x004C9600
BOOL sDoorMsg::Persistence()
{
    if (!sScrMsg::Persistence() || PersistentVersion(kDoorMsgVer) != kDoorMsgVer)
        return FALSE;
    Persistent(ActionType);
    return TRUE;
}

class cDoorSrv : public cScriptServiceImplBase<IDoorScriptService, &IID_IDoorScriptService> {
public:
    // Dromed.exe 0x004C93B0: TRUE when a door starts closing.
    virtual BOOL CloseDoor(object obj)
    {
        int status;

        if (!IsDoor(obj))
            return FALSE;
        status = GetDoorStatus(obj);
        if (status == kDoorClosed || status == kDoorClosing)
            return FALSE;
        DoorPhysActivate(obj, DOORPHYS_CLOSE);
        return TRUE;
    }

    // Dromed.exe 0x004C9400: always FALSE.
    virtual BOOL OpenDoor(object obj)
    {
        int status;

        if (IsDoor(obj)) {
            status = GetDoorStatus(obj);
            if (status != kDoorOpen && status != kDoorOpening)
                DoorPhysActivate(obj, DOORPHYS_OPEN);
        }
        return FALSE;
    }

    // Dromed.exe 0x004C9440: kDoorNoDoor for an object that is none.
    virtual int GetDoorState(object obj) { return IsDoor(obj) ? GetDoorStatus(obj) : kDoorNoDoor; }

    // Dromed.exe 0x004C9470
    virtual HRESULT ToggleDoor(object obj) { return IsDoor(obj) ? DoorPhysActivate(obj, DOORPHYS_TOGGLE) : 0; }
};

static cDoorSrv g_DoorSrvScriptService;
static sScrSrvRegData g_DoorSrvScrSrvRegData(&g_DoorSrvScriptService, &IID_IDoorScriptService);
