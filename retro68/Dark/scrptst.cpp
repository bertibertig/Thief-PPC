// Thief PPC: src\script\scrptst.cpp (Dromed.exe module scrptst.obj): the
// SCRIPTSTATE block (version 1.2) through IScriptMan::SaveLoad, whose IO
// function moves the bytes through the tag file. The engine features'
// database handler calls these for the mission partition.
//
// Port: the load counts the bytes it moves and logs the size once.

#include "scrptst.h"

#include "appagg.h"
#include "scrptapi.h"
#include "tagfile.h"
#include "thief_platform.h"

// Dromed.exe 0x006B1598, 0x006B15A8
static const TagFileTag kScriptStateTag = { "SCRIPTSTATE" };
static const TagVersion kScriptStateVer = { 1, 2 };

static ulong s_nMoved; // port: the bytes of the last load

// Dromed.exe 0x0044D400
static int ScriptStateIO(void *context, void *p, uint size)
{
    long moved = ((ITagFile *)context)->Move((char *)p, (int)size);

    if (moved > 0)
        s_nMoved += (ulong)moved;
    return (int)moved;
}

// Dromed.exe 0x0044D3B0: no version check on the save side.
void ScriptStateSave(ITagFile *file)
{
    TagVersion version = kScriptStateVer;
    IScriptMan *scriptMan;

    if (file->OpenBlock(&kScriptStateTag, &version) != 0)
        return;
    scriptMan = AppGetObj(IScriptMan);
    scriptMan->SaveLoad(ScriptStateIO, file, FALSE);
    file->CloseBlock();
    SafeRelease(scriptMan);
}

// Dromed.exe 0x0044D420: only a block of exactly version 1.2. 1.37 leaves
// a block of another version open; the port closes it.
void ScriptStateLoad(ITagFile *file)
{
    TagVersion version = kScriptStateVer;
    IScriptMan *scriptMan;

    if (file->OpenBlock(&kScriptStateTag, &version) != 0)
        return;
    if (version.major != kScriptStateVer.major || version.minor != kScriptStateVer.minor) {
        file->CloseBlock();
        return;
    }
    s_nMoved = 0;
    scriptMan = AppGetObj(IScriptMan);
    scriptMan->SaveLoad(ScriptStateIO, file, TRUE);
    file->CloseBlock();
    SafeRelease(scriptMan);
    ThiefLogAlways("scripts: SCRIPTSTATE %lu bytes loaded", s_nMoved);
}
