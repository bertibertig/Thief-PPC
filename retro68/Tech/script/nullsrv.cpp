// Thief PPC: x:\prj\tech\libsrc\script\nullsrv.cpp (Dromed.exe module
// nullsrv.obj): the null script service (nullsrv.h), a static object
// registered as a script service.

#include "nullsrv.h"

#include "thief_platform.h"

// LG's interface ID 0xF2 (the port's GUID pattern, comtools.h).
DEFINE_LG_GUID(IID_INullScriptService, 0xF2);

class cNullScrSrv : public cScriptServiceImplBase<INullScriptService, &IID_INullScriptService> {
private:
    // Dromed.exe 0x006318F0 (all twenty slots)
    static void NullCall()
    {
        CriticalMsg("Script service is not supported!", "r:\\prj\\campatch\\libsrc\\script\\nullsrv.cpp", 0x7D);
    }

    virtual void Null1() { NullCall(); }
    virtual void Null2() { NullCall(); }
    virtual void Null3() { NullCall(); }
    virtual void Null4() { NullCall(); }
    virtual void Null5() { NullCall(); }
    virtual void Null6() { NullCall(); }
    virtual void Null7() { NullCall(); }
    virtual void Null8() { NullCall(); }
    virtual void Null9() { NullCall(); }
    virtual void Null10() { NullCall(); }
    virtual void Null11() { NullCall(); }
    virtual void Null12() { NullCall(); }
    virtual void Null13() { NullCall(); }
    virtual void Null14() { NullCall(); }
    virtual void Null15() { NullCall(); }
    virtual void Null16() { NullCall(); }
    virtual void Null17() { NullCall(); }
    virtual void Null18() { NullCall(); }
    virtual void Null19() { NullCall(); }
    virtual void Null20() { NullCall(); }
};

static cNullScrSrv g_cNullScrSrvScriptService;
static sScrSrvRegData g_cNullScrSrvScrSrvRegData(&g_cNullScrSrvScriptService, &IID_INullScriptService);

void NullScriptServiceForceLink()
{
}

// Port (scrptsrv.h): a not reconstructed service method, logged once.
void ScrSrvNotPorted(const char *pszMethod, int *pLogged)
{
    if (*pLogged)
        return;
    *pLogged = 1;
    ThiefLog("script service: %s is not ported yet", pszMethod);
}
