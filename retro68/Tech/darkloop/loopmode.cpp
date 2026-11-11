// Thief PPC: x:\prj\tech\libsrc\darkloop\loopmode.cpp: a loop mode, a
// copy of its description; it makes the dispatchers that run it.

#include "loopmode.h"
#include "loopdisp.h"

static const char kFile[] = "x:\\prj\\tech\\libsrc\\darkloop\\loopmode.cpp";

// Dromed.exe 0x0061A340
ILoopMode *LoopModeCreate(const sLoopModeDesc *desc)
{
    return new cLoopMode(desc);
}

// Dromed.exe 0x0061A400: the client ID array is copied too.
cLoopMode::cLoopMode(const sLoopModeDesc *desc) : m_nRefs(1)
{
    uint i;

    if (desc->ppClientIDs == NULL)
        CriticalMsg("Empty loop modes are not supported", kFile, 0x26);
    m_Desc = *desc;
    m_Desc.ppClientIDs = new tLoopClientID *[m_Desc.nClients];
    for (i = 0; i < desc->nClients; ++i)
        m_Desc.ppClientIDs[i] = desc->ppClientIDs[i];
}

// Dromed.exe 0x0061A490
cLoopMode::~cLoopMode()
{
    delete[] m_Desc.ppClientIDs;
}

// Dromed.exe 0x0061A370
HRESULT cLoopMode::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_ILoopMode) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x0061A3D0
ULONG cLoopMode::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x0061A500: a dispatcher for all messages.
HRESULT cLoopMode::CreateDispatch(sLoopModeInitParmList init, ILoopDispatch **ppDispatch)
{
    return CreatePartialDispatch(init, kMsgsAll, ppDispatch);
}

// Dromed.exe 0x0061A4B0
HRESULT cLoopMode::CreatePartialDispatch(sLoopModeInitParmList init, tLoopMessageSet messages,
                                         ILoopDispatch **ppDispatch)
{
    *ppDispatch = new cLoopDispatch(this, init, messages);
    return *ppDispatch != NULL ? S_OK : E_FAIL;
}
