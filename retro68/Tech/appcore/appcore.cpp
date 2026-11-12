// Thief PPC: x:\prj\tech\libsrc\appcore\appcore.cpp: the application
// core: the application aggregate and _AppMain, which builds the
// application through the game's AppCreateObjects, AppInit and AppMain
// (and AppExit at the exit).

#include "appcore.h"
#include "appagg.h"

#include <stdlib.h>

static IAggregate *g_pAggregate;   // 0x00A7C170
static int g_fAppInitialized;      // 0x00A7C174
static int g_fAppMainReturned;     // 0x00A7C16C

// Dromed.exe 0x005DB550
HRESULT AppAggregateCreate(REFIID)
{
    g_pAggregate = CreateGenericAggregate("Application Aggregate", TRUE);
    if (g_pAggregate == NULL)
        CriticalMsg("Failed to create application aggregate", "x:\\prj\\tech\\libsrc\\appcore\\appcore.cpp", 0x1D);
    AppSetAggregate(g_pAggregate);
    return g_pAggregate != NULL ? S_OK : E_FAIL;
}

// Dromed.exe 0x005DB5A0
void AppOnExit(void)
{
    if (g_fAppInitialized)
        AppExit();
    if (g_pAggregate != NULL) {
        g_pAggregate->End();
        g_pAggregate->ReleaseAll();
        g_pAggregate = NULL;
    }
}

// Dromed.exe 0x005DB5E0: the aggregate, the application's objects, the
// aggregate's init (every member's connect and init), the application's
// init, then its main.
// Not reconstructed: lg.ini's MakeAllCodeWritable (no code pages to
// unprotect on the Mac).
int _AppMain(int argc, const char *argv[])
{
    int result;

    AppAggregateCreate(&IID_IAggregate);
    if (AppCreateObjects(argc, argv) != 0)
        return 1;
    atexit(AppOnExit);
    if (g_pAggregate != NULL)
        g_pAggregate->Init();
    if (AppInit() != 0)
        return 1;
    g_fAppInitialized = 1;
    result = AppMain(argc, argv);
    g_fAppMainReturned = 1;
    return result;
}
