// Thief PPC: src\framewrk\gamestr.h: the game strings (gamestr.cpp), the
// strings of the .str resources by table and name, and the object
// strings of a table: a string property per table ("objnames" GameName,
// "objdescs" GameDesc) whose values name the object's string.
//
// An aggregate member (IID_IGameStrings). Slot order as in Dromed.exe:
// 0x0C FetchString, 0x10 RegisterProp, 0x14 FetchObjString, 0x18 DumpProp,
// 0x1C LoadProp, 0x20 StripProp, 0x24 ModernizeProp. Port: the strings
// come back as cScrStr (1.37: cAnsiStr), the script services' string.
#ifndef GAMESTR_H
#define GAMESTR_H

#include "comtools.h"
#include "objtype.h"
#include "scrpttyp.h"

DECLARE_LG_GUID(IID_IGameStrings);

struct IStringProperty;

struct IGameStrings : public IUnknown {
    // The string name of table (relpath.crf, table.str); def when there
    // is none or name is empty.
    virtual cScrStr FetchString(const char *table, const char *name, const char *def = "",
                                const char *relpath = "strings") = 0;
    // prop's values are the object strings of table ("name: \"text\"").
    virtual HRESULT RegisterProp(const char *table, IStringProperty *prop) = 0;
    // obj's string of a registered table.
    virtual cScrStr FetchObjString(ObjID obj, const char *table) = 0;
    // Editor tools (not ported).
    virtual HRESULT DumpProp(const char *table) = 0;
    virtual HRESULT LoadProp(const char *table) = 0;
    virtual HRESULT StripProp(const char *table) = 0;
    virtual HRESULT ModernizeProp(const char *table) = 0;
};

void GameStringsCreate(void); // Dromed.exe 0x00415E00

#endif
