// Thief PPC: x:\prj\tech\libsrc\lg\appagg.cpp.

#include "appagg.h"

static IUnknown *g_pAppAggregate;

// Dromed.exe 0x005D1330
void *AppGetAggregated(REFIID id)
{
    void *object;

    if (g_pAppAggregate != NULL && g_pAppAggregate->QueryInterface(id, &object) == S_OK)
        return object;
    return NULL;
}

// Dromed.exe 0x005D1360
void AppSetAggregate(IUnknown *aggregate)
{
    if (g_pAppAggregate != NULL)
        CriticalMsg("Application aggregate already set", "x:\\prj\\tech\\libsrc\\lg\\appagg.cpp", 0x24);
    g_pAppAggregate = aggregate;
}
