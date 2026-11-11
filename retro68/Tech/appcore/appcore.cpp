// Thief PPC: x:\prj\tech\libsrc\appcore\appcore.cpp (part).

#include "appcore.h"
#include "appagg.h"

static IAggregate *g_pAggregate;
static int g_fAppInitialized;

// Dromed.exe 0x005DB550
HRESULT AppAggregateCreate(REFIID)
{
    g_pAggregate = CreateGenericAggregate("Application Aggregate", TRUE);
    if (g_pAggregate == NULL)
        CriticalMsg("Failed to create application aggregate", "x:\\prj\\tech\\libsrc\\appcore\\appcore.cpp", 0x1D);
    AppSetAggregate(g_pAggregate);
    return g_pAggregate != NULL ? S_OK : E_FAIL;
}

// Dromed.exe 0x005DB5A0 (_AppExit is not reconstructed yet).
void AppOnExit(void)
{
    if (g_fAppInitialized) {
        // _AppExit()
    }
    if (g_pAggregate != NULL) {
        g_pAggregate->End();
        g_pAggregate->ReleaseAll();
        g_pAggregate = NULL;
    }
}
