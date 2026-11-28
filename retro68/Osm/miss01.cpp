// Thief PPC: ..\src\miss01.scr, victory.scr, evidence.scr (miss01.osm,
// the training mission's module): gen.osm's 139 classes, then the
// mission's 30 (the TrainingTest family, VOManager, the victory and
// evidence checkers). Reconstructed so far: gen's (gen.cpp); the
// mission's wait on their engine systems (docs/todo.md, step 3.4).
//
// miss01.osm exports only _ScriptModuleInit@20 (0x1003FB3B) and imports
// nothing from other modules.

#include "gen.h"

// gen's classes, then the mission's (none reconstructed yet).
static cScriptModule g_Miss01Module(g_aGenClasses, g_nGenClasses);

// miss01.osm 0x1003FB3B (_ScriptModuleInit@20)
static BOOL Miss01ModuleInit(const char *pszName, IScriptMan *pScriptMan, tScriptPrintFunc pPrintFunc, IUnknown *,
                             IScriptModule **ppModule)
{
    return g_Miss01Module.ModuleInit(pszName, pScriptMan, pPrintFunc, ppModule);
}

static BOOL s_bMiss01Registered = ScriptModuleRegister("miss01", Miss01ModuleInit);
