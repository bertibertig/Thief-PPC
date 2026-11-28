// Thief PPC: src\framewrk\gamestr.cpp (Dromed.exe module gamestr.obj):
// the game strings (gamestr.h).
//
// Reconstructed: FetchString, RegisterProp, FetchObjString with
// ParsePropString and SafetyPupSays, GameStringsCreate.
// Port: the resource manager is not ported; the tables are bound by the
// stand-in binder (StandInBindStringRes, Dark/UnportedPanels.cpp), which
// parses each .str once (Tech/namedres/resstr.cpp) and keeps it. 1.37
// binds a registered table with no path (the resource manager's default
// paths); the port looks in "strings" (strings.crf), where objnames and
// objdescs are. Not ported (editor tools, logged once): DumpProp,
// LoadProp, StripProp, ModernizeProp.

#include "gamestr.h"

#include <stdio.h>
#include <string.h>

#include "aggmemb.h"
#include "appagg.h"
#include "hashpp.h"
#include "iobjsys.h"
#include "propface.h"
#include "resstr.h"
#include "thief_platform.h"
#include "traitman.h"
#include "UnportedPanels.h"

// LG's interface ID.
DEFINE_LG_GUID(IID_IGameStrings, 0x194);

static const char kFile[] = "r:\\prj\\campatch\\skup\\campatch\\src\\gamestr.cpp";

// A registered table (1.37: name +0x00, prop +0x0C, resource +0x10).
struct sGameStringTable {
    char *name;
    IStringProperty *prop;
    cStringResource *res;
    BOOL bound;
};

class cGameStrings : public IGameStrings {
public:
    cGameStrings(IUnknown *outer);
    virtual ~cGameStrings();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual cScrStr FetchString(const char *table, const char *name, const char *def, const char *relpath);
    virtual HRESULT RegisterProp(const char *table, IStringProperty *prop);
    virtual cScrStr FetchObjString(ObjID obj, const char *table);
    virtual HRESULT DumpProp(const char *) { return NotPorted("DumpProp"); }
    virtual HRESULT LoadProp(const char *) { return NotPorted("LoadProp"); }
    virtual HRESULT StripProp(const char *) { return NotPorted("StripProp"); }
    virtual HRESULT ModernizeProp(const char *) { return NotPorted("ModernizeProp"); }

private:
    static void SafetyPupSays(char *name);
    static void ParsePropString(const char *value, char *name, int nameSize, const char **text, int *textLen);
    static HRESULT NotPorted(const char *what)
    {
        static int logged;

        if (!logged) {
            logged = TRUE;
            ThiefLogAlways("gamestr: %s not ported", what);
        }
        return E_NOTIMPL;
    }
    static HRESULT ControlRelease(void *strings)
    {
        delete (cGameStrings *)strings;
        return S_OK;
    }
    // Port: the tables' properties go at the aggregate's End, before the
    // property manager's End destroys every property (whoever holds it);
    // 1.37 releases them in the destructor, after that (a release of a
    // freed property, harmless on Windows by chance).
    static HRESULT ControlEnd(void *strings)
    {
        ((cGameStrings *)strings)->ReleaseProps();
        return S_OK;
    }
    void ReleaseProps();

    IUnknown *m_pOuter;
    cHashTable<const char *, sGameStringTable *, cCaselessStringHashFunctions> m_Tables; // +0x10
};

cGameStrings::cGameStrings(IUnknown *outer) : m_pOuter(outer), m_Tables(0x65)
{
    sAggAddInfo info;

    if (outer != NULL) {
        info.pID = &IID_IGameStrings;
        info.pszName = "IID_IGameStrings";
        info.pAggregated = this;
        info.pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, NULL, ControlEnd, NULL);
        info.controlPriority = 0x4000;
        info.pControlConstraints = NULL;
        AddToAggregate(outer, &info, 1);
        info.pControl->Release();
    }
}

void cGameStrings::ReleaseProps()
{
    sGameStringTable *table;
    int i;

    for (i = m_Tables.IterFirst(); i >= 0; i = m_Tables.IterNext(i)) {
        if (m_Tables.Lookup(m_Tables.IterKey(i), &table))
            SafeRelease(table->prop);
    }
}

cGameStrings::~cGameStrings()
{
    sGameStringTable *table;
    int i;

    for (i = m_Tables.IterFirst(); i >= 0; i = m_Tables.IterNext(i)) {
        if (m_Tables.Lookup(m_Tables.IterKey(i), &table)) {
            SafeRelease(table->prop);
            f_free(table->name);
            delete table;
        }
    }
}

// Dromed.exe 0x00415D40: an object name as a string name ('#' 'p',
// '-' 'n', ' ' '_').
void cGameStrings::SafetyPupSays(char *name)
{
    for (; *name != '\0'; ++name) {
        if (*name == '#')
            *name = 'p';
        else if (*name == '-')
            *name = 'n';
        else if (*name == ' ')
            *name = '_';
    }
}

// Dromed.exe 0x00416820: a property value name: "text"; no colon, the
// value is the name; text is what the first two quotes after the colon
// enclose ("" without both).
void cGameStrings::ParsePropString(const char *value, char *name, int nameSize, const char **text, int *textLen)
{
    const char *colon = strchr(value, ':'), *open, *close;
    int n = colon != NULL ? (int)(colon - value) : (int)strlen(value);

    if (n > nameSize - 1)
        n = nameSize - 1;
    memcpy(name, value, n);
    name[n] = '\0';
    *text = "";
    *textLen = 0;
    if (colon != NULL && (open = strchr(colon + 1, '"')) != NULL && (close = strchr(open + 1, '"')) != NULL) {
        *text = open + 1;
        *textLen = (int)(close - open - 1);
    }
}

// Dromed.exe 0x00415F20
cScrStr cGameStrings::FetchString(const char *table, const char *name, const char *def, const char *relpath)
{
    cStringResource *res;
    const char *str;

    if (name == NULL || *name == '\0')
        return cScrStr(def);
    res = StandInBindStringRes(table, relpath != NULL ? relpath : "strings");
    if (res == NULL || (str = res->StringLock(name)) == NULL)
        return cScrStr(def);
    return cScrStr(str);
}

// Dromed.exe 0x00416040
HRESULT cGameStrings::RegisterProp(const char *table, IStringProperty *prop)
{
    sGameStringTable *entry;

    if (m_Tables.Lookup(table, &entry)) {
        SafeRelease(entry->prop);
    } else {
        entry = new sGameStringTable;
        entry->name = (char *)f_malloc(strlen(table) + 1);
        strcpy(entry->name, table);
        entry->res = NULL;
        entry->bound = FALSE;
        m_Tables.Insert(entry->name, entry);
    }
    entry->prop = prop;
    if (prop != NULL)
        prop->AddRef();
    return S_OK;
}

// Dromed.exe 0x00416150: the object's value names the string (the
// object's own name, or its archetype's, when it has none); the
// resource's string of that name, else the value's text.
cScrStr cGameStrings::FetchObjString(ObjID obj, const char *table)
{
    sGameStringTable *entry = NULL;
    IObjectSystem *objSys;
    ITraitManager *traits;
    const char *value, *text, *objName, *str;
    char name[0x80];
    int textLen;
    cScrStr result;

    if (!m_Tables.Lookup(table, &entry) || entry == NULL) {
        CriticalMsg(LogFmt("No registered string table named %s", table), kFile, 0);
        return result;
    }
    if (!entry->bound) {
        entry->res = StandInBindStringRes(entry->name, "strings");
        entry->bound = TRUE;
    }
    if (entry->prop == NULL || !entry->prop->Get(obj, &value) || value == NULL) {
        objSys = AppGetObj(IObjectSystem);
        traits = AppGetObj(ITraitManager);
        objName = objSys->GetName(obj);
        if (objName == NULL) {
            ObjID arch = traits->GetArchetype(obj);

            objName = arch != OBJ_NULL ? objSys->GetName(arch) : NULL;
        }
        SafeRelease(traits);
        SafeRelease(objSys);
        if (objName == NULL)
            return result;
        snprintf(name, sizeof(name), "%s", objName);
        SafetyPupSays(name);
        text = "";
        textLen = 0;
    } else {
        ParsePropString(value, name, sizeof(name), &text, &textLen);
    }
    if (entry->res != NULL && (str = entry->res->StringLock(name)) != NULL)
        return cScrStr(str);
    if (textLen > 0) {
        char *buf = (char *)f_malloc(textLen + 1);

        memcpy(buf, text, textLen);
        buf[textLen] = '\0';
        result = buf;
        f_free(buf);
    }
    return result;
}

// Dromed.exe 0x00415E00
void GameStringsCreate(void)
{
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);

    new cGameStrings(outer);
    SafeRelease(outer);
}
