// Thief PPC: x:\prj\tech\libsrc\script\scrptmod.cpp (Dromed.exe module
// scrptmod.obj): loading and freeing a script module.
//
// 1.37 loads the .osm as a DLL (LoadLibrary of the full path), calls its
// _ScriptModuleInit@20 with the file name, the manager, the print
// function and the allocator, and keeps the DLL handle next to the
// module; FreeModule releases the module and frees the DLL.
//
// Port deviation: there are no DLLs. The script classes are linked into
// the program and each module registers its init function under its
// base name (ScriptModuleRegister, e.g. "gen" for gen.osm); LoadModule
// looks the file name up there, without case and extension. The
// registry entry stands in for the DLL handle; the allocator argument is
// NULL (the linked-in scripts use the program's malloc).

#include "scrptman.h"

enum { kMaxRegisteredModules = 32 };

struct sScrModuleReg {
    char szName[kScrMaxModuleName + 1];
    tScriptModuleInitFunc pfnInit;
};

static sScrModuleReg s_aModules[kMaxRegisteredModules];
static uint s_nModules;

// The base name: no directory, no extension.
static void ModuleBaseName(const char *pszName, char *buffer, uint size)
{
    const char *base = pszName, *p;
    char *dot;

    for (p = pszName; *p != 0; ++p) {
        if (*p == '\\' || *p == '/' || *p == ':')
            base = p + 1;
    }
    snprintf(buffer, size, "%s", base);
    dot = strrchr(buffer, '.');
    if (dot != NULL)
        *dot = 0;
}

static sScrModuleReg *FindModuleReg(const char *pszName)
{
    char name[kScrMaxModuleName + 1];
    uint i;

    ModuleBaseName(pszName, name, sizeof(name));
    for (i = 0; i < s_nModules; ++i) {
        if (_stricmp(s_aModules[i].szName, name) == 0)
            return &s_aModules[i];
    }
    return NULL;
}

BOOL ScriptModuleRegister(const char *pszName, tScriptModuleInitFunc pfnInit)
{
    sScrModuleReg *reg = FindModuleReg(pszName);

    if (reg == NULL) {
        if (s_nModules >= kMaxRegisteredModules)
            return FALSE;
        reg = &s_aModules[s_nModules++];
        ModuleBaseName(pszName, reg->szName, sizeof(reg->szName));
    }
    reg->pfnInit = pfnInit;
    return TRUE;
}

void ScriptModuleRegistryClear()
{
    s_nModules = 0;
}

// Dromed.exe 0x006317C0: TRUE with the module in info; else info is
// cleared.
BOOL cScriptMan::LoadModule(const char *pszFileName, sScrModuleInfo *info)
{
    sScrModuleReg *reg = FindModuleReg(pszFileName);

    info->hModule = reg;
    if (reg != NULL) {
        if (reg->pfnInit(pszFileName, this, m_pfnPrint, NULL, &info->pModule))
            return TRUE;
        info->hModule = NULL;
    }
    info->pModule = NULL;
    return FALSE;
}

// Dromed.exe 0x00631840
void cScriptMan::FreeModule(sScrModuleInfo *info)
{
    if (info->pModule != NULL)
        info->pModule->Release();
    info->pModule = NULL;
    info->hModule = NULL;
}
