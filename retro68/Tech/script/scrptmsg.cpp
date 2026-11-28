// Thief PPC: x:\prj\tech\libsrc\script\scrptmsg.cpp (Dromed.exe module
// scrptmsg.obj): the factories and the persistence of the two message
// types (format in scrptmsg.h).

#include "scrptmsg.h"

HRESULT sScrMsg::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = (IUnknown *)this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x00630540: the factory returns the sPersistent part.
static sPersistent *g_PersistFactorysScrMsg()
{
    return new sScrMsg;
}

static sPersistReg g_PersistRegsScrMsg(g_PersistFactorysScrMsg, "sScrMsg");

// Dromed.exe 0x006305E0
const char *sScrMsg::GetName()
{
    return "sScrMsg";
}

// Dromed.exe 0x006305F0: a version other than 1 fails before any field.
BOOL sScrMsg::Persistence()
{
    if (PersistentVersion(kScrMsgVer) != kScrMsgVer)
        return FALSE;
    Persistent(from);
    Persistent(to);
    Persistent(message);
    Persistent(time);
    Persistent(flags);
    Persistent(data);
    Persistent(data2);
    Persistent(data3);
    return TRUE;
}

// Dromed.exe 0x006306B0
static sPersistent *g_PersistFactorysScrTimerMsg()
{
    return new sScrTimerMsg;
}

static sPersistReg g_PersistRegsScrTimerMsg(g_PersistFactorysScrTimerMsg, "sScrTimerMsg");

// Dromed.exe 0x00630770
const char *sScrTimerMsg::GetName()
{
    return "sScrTimerMsg";
}

// Dromed.exe 0x00630780
BOOL sScrTimerMsg::Persistence()
{
    if (!sScrMsg::Persistence() || PersistentVersion(kScrTimerMsgVer) != kScrTimerMsgVer)
        return FALSE;
    Persistent(name);
    return TRUE;
}
