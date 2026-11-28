// Thief PPC: ..\src\gen.scr (gen.osm, and the first 139 classes of
// miss01.osm): the reconstructed classes and gen.osm's module.
//
// 1.37 loads no gen.osm for the training (the mission names only
// miss01, which carries gen's classes); the module is registered under
// its name for missions and the editor's script_load that name it.

#include "gen.h"

#include "linkscpt.h"
#include "objscrpt.h"

// miss01.osm 0x10017CC0
void cScr_JAccuse::OnSlain_(sSlayMsg &msg, cMultiParm *pReply)
{
    object culprit(msg.culprit);
    object player = g_pObjectSrv->Named("Player");
    true_bool accuse(FALSE);

    if (g_pLinkSrv->AnyExist(linkkind("CulpableFor"), player, object(self)))
        accuse = TRUE;
    if (culprit == player)
        accuse = TRUE;
    else if (culprit != object(0) && g_pLinkSrv->AnyExist(linkkind("CulpableFor"), player, culprit))
        accuse = TRUE;
    if (accuse)
        PostMessage(player, "J'Accuse");
    cScr_RootScript::OnSlain_(msg, pReply);
}

// The installers of gen.scr in 1.37's order (RootScript at 0, JAccuse at
// 93 of 139); only the reconstructed ones.
const sScrClassInstall g_aGenClasses[] = {
    {"RootScript", "EngineRootScript", MakeScript<cScr_RootScript>}, // MakeRootScript 0x1004049E
    {"JAccuse", "RootScript", MakeScript<cScr_JAccuse>},             // MakeJAccuse 0x10043C82
};
const uint g_nGenClasses = sizeof(g_aGenClasses) / sizeof(g_aGenClasses[0]);

static cScriptModule g_GenModule(g_aGenClasses, sizeof(g_aGenClasses) / sizeof(g_aGenClasses[0]));

// gen.osm's _ScriptModuleInit@20
static BOOL GenModuleInit(const char *pszName, IScriptMan *pScriptMan, tScriptPrintFunc pPrintFunc, IUnknown *,
                          IScriptModule **ppModule)
{
    return g_GenModule.ModuleInit(pszName, pScriptMan, pPrintFunc, ppModule);
}

static BOOL s_bGenRegistered = ScriptModuleRegister("gen", GenModuleInit);
