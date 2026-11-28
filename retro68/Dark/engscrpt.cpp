// Thief PPC: src\script\engscrpt.cpp (Dromed.exe module engscrpt.obj),
// part: the debug script service (engscrpt.h), a static service
// registered with the script manager.
//
// Port: mprintf's text goes to the debug log ("mprint: "); Break has no
// debugger to call (hello_debugger), it logs.

#include "engscrpt.h"

#include <stdio.h>

#include "command.h"
#include "thief_platform.h"

// LG's interface ID (0x006850B0 in 1.37).
DEFINE_LG_GUID(IID_IDebugScriptService, 0xD7);

class cDebugScrSrv : public cScriptServiceImplBase<IDebugScriptService, &IID_IDebugScriptService> {
public:
    // Dromed.exe 0x004C9760: mprintf("%s%s%s%s%s%s%s%s", ...).
    virtual HRESULT MPrint(const cScrStr &s1, const cScrStr &s2, const cScrStr &s3, const cScrStr &s4,
                           const cScrStr &s5, const cScrStr &s6, const cScrStr &s7, const cScrStr &s8)
    {
        ThiefLog("mprint: %s%s%s%s%s%s%s%s", (const char *)s1, (const char *)s2, (const char *)s3,
                 (const char *)s4, (const char *)s5, (const char *)s6, (const char *)s7, (const char *)s8);
        return S_OK;
    }

    // Dromed.exe 0x004C97B0: the first string is the command, the rest its
    // arguments ("%s %s%s%s%s%s%s%s" into 1024 bytes), run by the command
    // system.
    virtual HRESULT Command(const cScrStr &s1, const cScrStr &s2, const cScrStr &s3, const cScrStr &s4,
                            const cScrStr &s5, const cScrStr &s6, const cScrStr &s7, const cScrStr &s8)
    {
        char buffer[1024];

        snprintf(buffer, sizeof(buffer), "%s %s%s%s%s%s%s%s", (const char *)s1, (const char *)s2,
                 (const char *)s3, (const char *)s4, (const char *)s5, (const char *)s6, (const char *)s7,
                 (const char *)s8);
        CommandExecute(buffer);
        return S_OK;
    }

    // Dromed.exe 0x004C9830 (hello_debugger)
    virtual HRESULT Break()
    {
        ThiefLog("script: Debug.Break");
        return S_OK;
    }
};

static cDebugScrSrv g_DebugScrSrvScriptService;
static sScrSrvRegData g_DebugScrSrvScrSrvRegData(&g_DebugScrSrvScriptService, &IID_IDebugScriptService);
