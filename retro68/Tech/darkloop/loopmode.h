// Thief PPC: x:\prj\tech\libsrc\darkloop\loopmode.h (0x34 bytes in the
// original: vtable, references, the description).
#ifndef LOOPMODE_H
#define LOOPMODE_H

#include "loopapi.h"

class cLoopMode : public ILoopMode {
public:
    cLoopMode(const sLoopModeDesc *desc);
    virtual ~cLoopMode();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

    virtual const sLoopModeName *GetName() { return &m_Desc.name; }
    virtual HRESULT CreateDispatch(sLoopModeInitParmList init, ILoopDispatch **ppDispatch);
    virtual HRESULT CreatePartialDispatch(sLoopModeInitParmList init, tLoopMessageSet messages,
                                          ILoopDispatch **ppDispatch);
    virtual const sLoopModeDesc *Describe() { return &m_Desc; }

private:
    ulong m_nRefs;
    sLoopModeDesc m_Desc;
};

ILoopMode *LoopModeCreate(const sLoopModeDesc *desc);

#endif
