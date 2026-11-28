// Thief PPC: x:\prj\tech\libsrc\script\smodinfo.h (and smodinfo.cpp): the
// script manager's loaded modules, an array of { module, library handle }
// (8 bytes each) searched by the module's name without case.
#ifndef SMODINFO_H
#define SMODINFO_H

#include "dynarray.h"
#include "scrptapi.h"

struct sScrModuleInfo {
    IScriptModule *pModule;
    void *hModule; // the DLL in 1.37; the port's registry entry
};

class cScrModuleInfoTable : public cDynArray<sScrModuleInfo> {
public:
    void Insert(const sScrModuleInfo &info);
    BOOL Remove(const char *pszName, sScrModuleInfo *pInfo);

private:
    static int SearchFunc(const void *pszName, const sScrModuleInfo *pInfo);
};

#endif
