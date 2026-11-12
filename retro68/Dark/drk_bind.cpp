// Thief PPC: src\dark\drk_bind.cpp (Dromed.exe module drk_bind.obj),
// Thief's own input binder variables: the weapon, the item and the
// inventory. Their procs need the weapon and inventory systems, which
// are not reconstructed yet: the stand-ins log the command.

#include <stdlib.h>

#include "gen_bind.h"
#include "thief_platform.h"

// Dromed.exe 0x00586A50, 0x00586AC0, 0x00586B90, 0x00586C30 (block,
// use_weapon and use_item, inv_select, jumpblock): stand-ins.
static char *UnportedProc(char *name, char *val, int)
{
    ThiefLog("drk_bind: %s %s (weapons and inventory are not reconstructed)", name, val);
    return NULL;
}

// Dromed.exe 0x0077D1B0
static IB_var g_drk_ib_vars[] = {
    { "block", "0", 0, UnportedProc, NULL, "" },
    { "use_weapon", "0", 0, UnportedProc, NULL, "" },
    { "use_item", "0", 0, UnportedProc, NULL, "" },
    { "inv_select", "0", 0, UnportedProc, NULL, "" },
    { "jumpblock", "0", 0, UnportedProc, NULL, "" },
    { "", "", 0, NULL, NULL, "" },
};

// Dromed.exe 0x00586DB0
void InitDarkIBVars(void)
{
    g_pInputBinder->VarSet(g_drk_ib_vars);
}
