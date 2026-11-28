// Thief PPC: src\script\datascrs.cpp (Dromed.exe module datascrs.obj):
// the data script service (datascrs.h), a static service registered with
// the script manager.
//
// Reconstructed: the random numbers (the game's Rand, 0..0x7FFF).
// Not ported yet (logged no-ops returning "", no reconstructed script
// calls them): GetString and GetObjString, which go through the game
// strings (IGameStrings::FetchString / FetchObjString, gamestr.obj).

#include "datascrs.h"

#include "rand.h"

// LG's interface ID (0x00684F58 in 1.37).
DEFINE_LG_GUID(IID_IDataScriptService, 0x1A0);

class cDataSrv : public cScriptServiceImplBase<IDataScriptService, &IID_IDataScriptService> {
private:
    // Dromed.exe 0x004C8B50 (not ported: IGameStrings)
    virtual cScrStr GetString(const char *, const char *, const char *, const char *)
    {
        SCRSRV_NOT_PORTED("Data.GetString");
        return cScrStr();
    }

    // Dromed.exe 0x004C8BD0 (not ported: IGameStrings)
    virtual cScrStr GetObjString(ObjID, const char *)
    {
        SCRSRV_NOT_PORTED("Data.GetObjString");
        return cScrStr();
    }

    // Dromed.exe 0x004C8C70
    virtual int DirectRand() { return Rand(); }

    // Dromed.exe 0x004C8C40: low..high; low when high <= low.
    virtual int RandInt(int low, int high)
    {
        if (low < high)
            return Rand() % (high - low + 1) + low;
        return low;
    }

    // Dromed.exe 0x004C8C80: 0 .. 32767/32768.
    virtual float RandFlt0to1() { return (float)(Rand() & 0x7FFF) * (1.0f / 32768.0f); }

    // Dromed.exe 0x004C8CA0: -1 .. 16383/16384.
    virtual float RandFltNeg1to1() { return (float)((Rand() & 0x7FFF) - 0x4000) * (1.0f / 16384.0f); }
};

static cDataSrv g_DataSrvScriptService;
static sScrSrvRegData g_DataSrvScrSrvRegData(&g_DataSrvScriptService, &IID_IDataScriptService);
