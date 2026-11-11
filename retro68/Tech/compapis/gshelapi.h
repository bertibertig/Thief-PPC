// Thief PPC: x:\prj\tech\h\gshelapi.h: the game shell (wgshell.cpp in the
// original, the window and its message pump; on the Mac the platform
// layer). Only the interface; the loop calls BeginFrame/EndFrame and
// PumpEvents around each frame when the aggregate has a shell.
#ifndef GSHELAPI_H
#define GSHELAPI_H

#include "comtools.h"

DECLARE_LG_GUID(IID_IGameShell);

struct sGrBitmap;
struct Point;
typedef void (*tGSCursorCallbackFunc)(void);

#define kPumpAll 0

// Vtable slots from 0x0C.
struct IGameShell : public IUnknown {
    virtual void BeginFrame() = 0;
    virtual void EndFrame() = 0;
    virtual HRESULT BringToFront() = 0;
    virtual HRESULT Obsolete1() = 0;
    virtual void PumpEvents(int fPumpFlags) = 0;
    virtual int DisplayLock() = 0;
    virtual int DisplayUnlock() = 0;
    virtual void DisplayFlush() = 0;
    virtual ulong GetTimerTick() = 0;
    virtual void SetTimer(ulong tick) = 0;
    virtual int ShowHelp(const char *pszHelpFile, uint command, ulong data) = 0;
    virtual int SetOSCursor(sGrBitmap *bitmap, const Point *hotSpot) = 0;
    virtual int ShowOSCursor(int fShow) = 0;
    virtual void SetCursorCallback(tGSCursorCallbackFunc func) = 0;
    virtual int Exec(const char *pszCommandLine) = 0;
    virtual int SetFlags(int fFlags) = 0;
    virtual int GetFlags(int *pfFlags) = 0;
};

#endif
