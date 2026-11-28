// Thief PPC: src\script\scrptprp.h and scrptpr_.h: the "Scripts"
// property (scrptprp.cpp). An object's value names up to four script
// classes; an object's scripts are the classes of all its donors, the
// nearest first, down to the first donor whose value says "Don't
// Inherit". The property gives each concrete object its scripts in the
// script manager (IScriptMan::SetObjScripts / ForgetObj) whenever a
// value or the hierarchy changes, and keeps the mission's list of
// script modules (block ScrModules).
#ifndef SCRPTPRP_H
#define SCRPTPRP_H

#include "propface.h"

#define kScriptsPerProp 4

// 0x84 bytes, in the files as is (four 32-byte names, then a
// little-endian BOOL).
struct sScriptProp {
    char script[kScriptsPerProp][32];
    BOOL no_inherit;
};

DECLARE_LG_GUID(IID_IScriptProperty);
DECLARE_TYPED_PROPERTY(IScriptProperty, sScriptProp *);

// Dromed.exe 0x0044CB00: the property (it registers with the property
// manager), the script reactions (left out) and the modules' data path
// from the config's script_module_path.
void CreateScriptProp(void);

// Port: logs once how many concrete objects carry scripts and which of
// their classes no loaded module has (one line), and the mission's
// modules.
void ScriptPropLogSummary(void);

#endif
