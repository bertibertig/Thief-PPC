// Thief PPC: src\script\drscrpt.h: the door script message (sDoorMsg) the
// door physics sends a door on every change of its status (doorphys.cpp
// SendDoorMessages), and the door script service (IDoorScriptService,
// "Door" in the script modules).
//
// 1.37's sDoorMsg is 0x40 bytes: the sScrMsg (0x38), the action +0x38,
// the previous action +0x3C; the message is the action's name. Its
// persistence (Dromed.exe 0x004C9600) writes the sScrMsg's fields, int
// version 1 and the action (not the previous one).
#ifndef DRSCRPT_H
#define DRSCRPT_H

#include "objscrt.h"
#include "scrptmsg.h"
#include "scrptsrv.h"

#define kDoorMsgVer 1

struct sDoorMsg : public sScrMsg {
    enum eDoorAction { kOpen, kClose, kOpening, kClosing, kHalt };

    sDoorMsg() : ActionType(kOpen), PrevActionType(kOpen) {}
    sDoorMsg(ObjID obj, eDoorAction action, eDoorAction prevAction);

    PERSIST_DECLARE_PERSISTENT();

    int ActionType;
    int PrevActionType;
};

// Slot order of 1.37's cDoorSrv vtable: Init 0x0C, End 0x10, CloseDoor
// 0x14, OpenDoor 0x18, GetDoorState 0x1C, ToggleDoor 0x20. LG's IID 0xF6
// (0x00685040).
DECLARE_LG_GUID(IID_IDoorScriptService);

struct IDoorScriptService : public IAutoScriptService {
    virtual BOOL CloseDoor(object obj) = 0;
    virtual BOOL OpenDoor(object obj) = 0;
    virtual int GetDoorState(object obj) = 0;
    virtual HRESULT ToggleDoor(object obj) = 0;
};

#endif
