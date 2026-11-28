// Thief PPC: x:\prj\tech\libsrc\script\nullsrv.h: the null script
// service, what IScriptMan::GetService returns for a service nobody
// exposed. Its 20 methods after Init and End (vtable 0x0069A3E0, slots
// 0x14..0x60) are one function in 1.37: a CriticalMsg "Script service is
// not supported!". A script calling a method of a missing service lands
// there whatever the method was.
#ifndef NULLSRV_H
#define NULLSRV_H

#include "scrptsrv.h"

DECLARE_LG_GUID(IID_INullScriptService);

struct INullScriptService : public IAutoScriptService {
    virtual void Null1() = 0;
    virtual void Null2() = 0;
    virtual void Null3() = 0;
    virtual void Null4() = 0;
    virtual void Null5() = 0;
    virtual void Null6() = 0;
    virtual void Null7() = 0;
    virtual void Null8() = 0;
    virtual void Null9() = 0;
    virtual void Null10() = 0;
    virtual void Null11() = 0;
    virtual void Null12() = 0;
    virtual void Null13() = 0;
    virtual void Null14() = 0;
    virtual void Null15() = 0;
    virtual void Null16() = 0;
    virtual void Null17() = 0;
    virtual void Null18() = 0;
    virtual void Null19() = 0;
    virtual void Null20() = 0;
};

// Keeps nullsrv.cpp (its static registration) in the link.
void NullScriptServiceForceLink();

#endif
