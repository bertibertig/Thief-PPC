// Thief PPC: src\script\engscrpt.h (part): the debug script service
// (IDebugScriptService, "Debug" in the script modules): print to the
// monochrome log, run an editor command, break into the debugger.
//
// Slot order of 1.37's cDebugScrSrv vtable (0x006850C0): Init 0x0C, End
// 0x10, MPrint 0x14, Command 0x18, Break 0x1C. LG's IID 0xD7
// (0x006850B0). The script modules pass eight strings (the unused ones
// empty). The header's EngineRootScript is the script modules' (Osm/).
#ifndef ENGSCRPT_H
#define ENGSCRPT_H

#include "scrptsrv.h"
#include "scrpttyp.h"

DECLARE_LG_GUID(IID_IDebugScriptService);

struct IDebugScriptService : public IAutoScriptService {
    virtual HRESULT MPrint(const cScrStr &s1, const cScrStr &s2, const cScrStr &s3, const cScrStr &s4,
                           const cScrStr &s5, const cScrStr &s6, const cScrStr &s7, const cScrStr &s8) = 0;
    virtual HRESULT Command(const cScrStr &s1, const cScrStr &s2, const cScrStr &s3, const cScrStr &s4,
                            const cScrStr &s5, const cScrStr &s6, const cScrStr &s7, const cScrStr &s8) = 0;
    virtual HRESULT Break() = 0;
};

#endif
