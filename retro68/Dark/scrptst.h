// Thief PPC: src\script\scrptst.h: the script manager's state in a
// mission file (block SCRIPTSTATE, version 1.2; the payload is
// IScriptMan::SaveLoad's, findings.md "Script library").
#ifndef SCRPTST_H
#define SCRPTST_H

struct ITagFile;

void ScriptStateSave(ITagFile *file); // Dromed.exe 0x0044D3B0
void ScriptStateLoad(ITagFile *file); // Dromed.exe 0x0044D420

#endif
