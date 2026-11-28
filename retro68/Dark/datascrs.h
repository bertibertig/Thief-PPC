// Thief PPC: src\script\datascrs.h: the data script service
// (IDataScriptService, "Data" in the script modules): strings from the
// game's string tables and random numbers.
//
// Slot order of 1.37's cDataSrv vtable (0x00684F70): Init 0x0C, End
// 0x10, GetString 0x14, GetObjString 0x18, DirectRand 0x1C, RandInt
// 0x20, RandFlt0to1 0x24, RandFltNeg1to1 0x28. LG's IID 0x1A0
// (0x00684F58).
#ifndef DATASCRS_H
#define DATASCRS_H

#include "objscrt.h"
#include "scrptsrv.h"
#include "scrpttyp.h"

DECLARE_LG_GUID(IID_IDataScriptService);

struct IDataScriptService : public IAutoScriptService {
    // The string table's value for name (default and relative path as
    // IGameStrings::FetchString takes them; the scripts pass "" and
    // "strings").
    virtual cScrStr GetString(const char *pszTable, const char *pszName, const char *pszDefault,
                              const char *pszRelPath) = 0;
    virtual cScrStr GetObjString(ObjID obj, const char *pszTable) = 0;
    virtual int DirectRand() = 0;
    virtual int RandInt(int low, int high) = 0;
    virtual float RandFlt0to1() = 0;
    virtual float RandFltNeg1to1() = 0;
};

#endif
