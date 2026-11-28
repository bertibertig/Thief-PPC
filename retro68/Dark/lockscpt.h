// Thief PPC: src\script\lockscpt.h: the lock script service
// (ILockedScriptService, "Locked" in the script modules): IsLocked 0x14
// after Init 0x0C and End 0x10. LG's IID 0xFB (0x006833D8).
#ifndef LOCKSCPT_H
#define LOCKSCPT_H

#include "objscrt.h"
#include "scrptsrv.h"

DECLARE_LG_GUID(IID_ILockedScriptService);

struct ILockedScriptService : public IAutoScriptService {
    virtual BOOL IsLocked(const object &obj) = 0;
};

#endif
