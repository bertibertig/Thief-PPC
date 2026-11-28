// Thief PPC: x:\prj\tech\libsrc\script\smodinfo.cpp (Dromed.exe module
// smodinfo.obj): the module table (smodinfo.h).

#include "smodinfo.h"

// Dromed.exe 0x00631620
void cScrModuleInfoTable::Insert(const sScrModuleInfo &info)
{
    Append(info);
}

// Dromed.exe 0x00631660: the first module of that name is copied out and
// replaced by the last one (the order is not kept).
BOOL cScrModuleInfoTable::Remove(const char *pszName, sScrModuleInfo *pInfo)
{
    uint i, last;

    for (i = 0; i < Size(); ++i) {
        if (SearchFunc(pszName, &(*this)[i]) == 0)
            break;
    }
    if (i >= Size())
        return FALSE;
    *pInfo = (*this)[i];
    last = Size() - 1;
    if (i != last)
        (*this)[i] = (*this)[last];
    SetSize(last);
    return TRUE;
}

// Dromed.exe 0x00631750
int cScrModuleInfoTable::SearchFunc(const void *pszName, const sScrModuleInfo *pInfo)
{
    return _stricmp((const char *)pszName, pInfo->pModule->GetName());
}
