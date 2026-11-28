// Thief PPC: src\script\scrptprp.cpp (Dromed.exe module scrptprp.obj),
// the "Scripts" property (scrptprp.h).
//
// cScriptProp is a sparse hash property of sScriptProp (0x84 bytes,
// cClassDataOps: zeroed when new, read and written as a block of the
// version's size) with the script manager +0xD8 and the mission's module
// list +0xDC (a list of names, newest first, kept without duplicates by
// a case-sensitive compare) and its count +0xE4. 1.37's object is 0xE8
// bytes; the store is a cNonDeletingStore<cScriptStore> (a sparse hash
// store) inside it (+0xBC), the port's is a generic sparse hash store of
// its own like the other properties'.
//
// - An object's scripts (rebuild_obj_scripts): the donors in order (the
//   object first), each one's script names that are not empty, until a
//   donor whose value has no_inherit; none means ForgetObj.
// - A change of a value (OnListenMsg, Delete) or of the hierarchy (the
//   trait manager's listener) rebuilds the object (if concrete) and all
//   its concrete heirs; Unset also forgets the object.
// - Notify: Create and Destroy send those script messages to the
//   object; Reset drops the modules, forgets all objects, clears the
//   manager's modules and ends the scripts; a mission's load and save
//   read and write the module names (block ScrModules 1.1, 128 bytes
//   per name, to the block's end).
//
// Left out: the editor's commands (script_load, script_drop,
// script_drop_all, script_dump_files), the structure description for
// the editor (IStructDescTools) and the script reactions
// (InitScriptReactions, arscript.obj, with the act/react system).

#include "scrptprp.h"

#include <string.h>

#include "appagg.h"
#include "config.h"
#include "dataops_.h"
#include "datapath.h"
#include "dbasemsg.h"
#include "dynarray.h"
#include "iobjsys.h"
#include "objtype.h"
#include "propert_.h"
#include "propstor.h"
#include "scrptapi.h"
#include "tagfile.h"
#include "thief_platform.h"
#include "traitman.h"

DEFINE_LG_GUID(IID_IScriptProperty, 0x348);

typedef char check_script_prop_size[sizeof(sScriptProp) == 0x84 ? 1 : -1];

// Dromed.exe 0x006B12E0
static const sPropertyDesc kScriptDesc = { "Scripts", 0x0, NULL, 1, 1, { NULL, NULL, NULL }, 0 };

// Dromed.exe 0x006754F0, 0x00675500
static const TagFileTag kScrModulesTag = { "ScrModules" };
static const TagVersion kScrModulesVer = { 1, 1 };

// Dromed.exe 0x007D3248: the modules' data path.
static Datapath s_ScriptPath;

// cScriptOps. Port: the ops live on the heap and go with the store (the
// port's generic sparse hash store over them stands in for 1.37's
// cScriptStore, the same table).
class cScriptOps : public cClassDataOps<sScriptProp> {
public:
    cScriptOps() : cClassDataOps<sScriptProp>(kDataOpsZeroNew, "128bl") {}

    virtual void OnFinalRelease() { delete this; }
};

typedef cGenericProperty<IScriptProperty, &IID_IScriptProperty, sScriptProp *> cScriptPropBase;

class cScriptProp : public cScriptPropBase {
public:
    // The names an object's scripts are made from (pointers into the
    // values).
    class cArray : public cDynArray<const char *> {
    };

    // Dromed.exe 0x0044CB00 (inlined there)
    cScriptProp(const sPropertyDesc *desc, IPropertyStore *store)
        : cScriptPropBase(desc, store), m_pScriptMan(AppGetObj(IScriptMan)), m_pModules(NULL), m_nModules(0)
    {
        TheProp = this;
        add_listener();
    }
    // Dromed.exe 0x0044CC70: the script manager is gone before the
    // property, so its reference is not released (as in 1.37).
    virtual ~cScriptProp()
    {
        TheProp = NULL;
        ClearModuleList();
    }

    // Dromed.exe 0x0044CC60
    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "sScriptProp", sizeof(sScriptProp) };
        return &desc;
    }

    virtual void Notify(ePropertyNotifyMsg msg, PropNotifyData data);
    virtual HRESULT Delete(ObjID obj);
    virtual void OnListenMsg(ePropertyListenMsg msg, ObjID obj, uPropListenerValue value);

    HRESULT AddModule(const char *name);
    void DropModule(const char *name);
    void DropAllModules();

    // Port: the summary line (ScriptPropLogSummary).
    void LogSummary();

    static cScriptProp *TheProp; // 0x007D3244

protected:
    struct sModule {
        sModule *next;
        sModule *prev;
        char *name;
    };

    int add_scripts_to_array(ObjID obj, cArray &array);
    void rebuild_obj_scripts(ObjID obj);
    void rebuild_all_scripts(ObjID obj);
    void add_listener();
    static void HierarchyListener(const sHierarchyMsg *msg, HierarchyListenerData data);
    void LoadModules(ITagFile *file);
    void SaveModules(ITagFile *file);

    // cSimpleListSet<sModule>: AddElem (prepends a name not there yet),
    // RemoveElem, RemoveAll.
    void AddModuleName(const char *name);
    void RemoveModuleName(const char *name);
    void ClearModuleList();

    IScriptMan *m_pScriptMan; // +0xD8
    sModule *m_pModules;      // +0xDC
    int m_nModules;           // +0xE4
};

cScriptProp *cScriptProp::TheProp = NULL;

// Dromed.exe 0x0044BE50: the value's names that are not empty; TRUE when
// the value stops the inheritance.
int cScriptProp::add_scripts_to_array(ObjID obj, cArray &array)
{
    sScriptProp *scripts;
    int i;

    if (!Get(obj, &scripts))
        return FALSE;
    for (i = 0; i < kScriptsPerProp; ++i) {
        if (scripts->script[i][0] != 0)
            array.Append(scripts->script[i]);
    }
    return scripts->no_inherit;
}

// Dromed.exe 0x0044BED0
void cScriptProp::rebuild_obj_scripts(ObjID obj)
{
    cArray array;
    IObjectQuery *query = m_pExemplars->GetAllDonors(obj);

    for (; !query->Done(); query->Next()) {
        if (add_scripts_to_array(query->Object(), array))
            break;
    }
    SafeRelease(query);
    if (array.Size() != 0)
        m_pScriptMan->SetObjScripts(obj, array.AsPointer(), array.Size());
    else
        m_pScriptMan->ForgetObj(obj);
}

// Dromed.exe 0x0044BF80
void cScriptProp::rebuild_all_scripts(ObjID obj)
{
    IObjectQuery *query;

    if (OBJ_IS_CONCRETE(obj))
        rebuild_obj_scripts(obj);
    for (query = m_pExemplars->GetAllHeirs(obj, kObjectConcrete); !query->Done(); query->Next())
        rebuild_obj_scripts(query->Object());
    SafeRelease(query);
}

void cScriptProp::AddModuleName(const char *name)
{
    sModule *module;

    for (module = m_pModules; module != NULL; module = module->next) {
        if (strcmp(name, module->name) == 0)
            return;
    }
    module = new sModule;
    module->name = new char[strlen(name) + 1];
    strcpy(module->name, name);
    module->prev = NULL;
    module->next = m_pModules;
    if (m_pModules != NULL)
        m_pModules->prev = module;
    m_pModules = module;
    ++m_nModules;
}

void cScriptProp::RemoveModuleName(const char *name)
{
    sModule *module;

    for (module = m_pModules; module != NULL; module = module->next) {
        if (strcmp(name, module->name) != 0)
            continue;
        if (module->prev != NULL)
            module->prev->next = module->next;
        else
            m_pModules = module->next;
        if (module->next != NULL)
            module->next->prev = module->prev;
        delete[] module->name;
        delete module;
        --m_nModules;
        return;
    }
}

void cScriptProp::ClearModuleList()
{
    sModule *module;

    while ((module = m_pModules) != NULL) {
        m_pModules = module->next;
        delete[] module->name;
        delete module;
    }
    m_nModules = 0;
}

// Dromed.exe 0x0044BFE0: the manager loads the module even when the list
// has it already.
HRESULT cScriptProp::AddModule(const char *name)
{
    AddModuleName(name);
    return m_pScriptMan->AddModule(name);
}

// Dromed.exe 0x0044C1C0
void cScriptProp::DropModule(const char *name)
{
    RemoveModuleName(name);
    m_pScriptMan->RemoveModule(name);
}

// Dromed.exe 0x0044C2E0
void cScriptProp::DropAllModules()
{
    ClearModuleList();
    m_pScriptMan->ClearModules();
}

// Dromed.exe 0x0044C500: the block open with exactly version 1.1.
static int OpenModulesBlock(ITagFile *file)
{
    TagVersion version = kScrModulesVer;
    long result = file->OpenBlock(&kScrModulesTag, &version);

    if (version.major != kScrModulesVer.major || version.minor != kScrModulesVer.minor) {
        file->CloseBlock();
        return FALSE;
    }
    return result >= 0;
}

// Dromed.exe 0x0044C380
void cScriptProp::LoadModules(ITagFile *file)
{
    char name[128];
    int named = 0, loaded = 0;

    if (!OpenModulesBlock(file))
        return;
    while (file->TellFromEnd() > 0) {
        file->Read(name, sizeof(name));
        name[sizeof(name) - 1] = 0; // port: 1.37 trusts the file's NUL
        AddModuleName(name);
        ++named;
        if (m_pScriptMan->AddModule(name) >= 0)
            ++loaded;
    }
    file->CloseBlock();
    // Port: once per load.
    ThiefLogAlways("scripts: the mission names %d script modules, %d loaded", named, loaded);
}

// Dromed.exe 0x0044C570
void cScriptProp::SaveModules(ITagFile *file)
{
    char name[128];
    sModule *module;

    if (!OpenModulesBlock(file))
        return;
    for (module = m_pModules; module != NULL; module = module->next) {
        strncpy(name, module->name, sizeof(name));
        name[sizeof(name) - 1] = 0;
        file->Write(name, sizeof(name));
    }
    file->CloseBlock();
}

// Dromed.exe 0x0044C600
void cScriptProp::HierarchyListener(const sHierarchyMsg *msg, HierarchyListenerData data)
{
    ((cScriptProp *)data)->rebuild_all_scripts(msg->obj);
}

// Dromed.exe 0x0044C620
void cScriptProp::add_listener()
{
    ITraitManager *traitMan = AppGetObj(ITraitManager);

    traitMan->Listen(HierarchyListener, this);
    SafeRelease(traitMan);
}

// Dromed.exe 0x0044C650
void cScriptProp::OnListenMsg(ePropertyListenMsg msg, ObjID obj, uPropListenerValue value)
{
    rebuild_all_scripts(obj);
    cScriptPropBase::OnListenMsg(msg, obj, value);
    if (msg == kListenPropUnset)
        m_pScriptMan->ForgetObj(obj);
}

// Dromed.exe 0x0044C690
HRESULT cScriptProp::Delete(ObjID obj)
{
    HRESULT result = cScriptPropBase::Delete(obj);

    rebuild_all_scripts(obj);
    return result;
}

// Dromed.exe 0x0044C6C0
void cScriptProp::Notify(ePropertyNotifyMsg msg, PropNotifyData data)
{
    ObjID obj = (ObjID)(long)data;

    switch (NOTIFY_MSG(msg)) {
    case kObjNotifyCreate: {
        sScrMsg scrMsg(obj, "Create");

        m_pScriptMan->SendMessage(&scrMsg, NULL);
        break;
    }
    case kObjNotifyDelete: {
        sScrMsg scrMsg(obj, "Destroy");

        m_pScriptMan->SendMessage(&scrMsg, NULL);
        break;
    }
    case kObjNotifyReset:
        ClearModuleList();
        m_pScriptMan->ForgetAllObjs();
        m_pScriptMan->ClearModules();
        m_pScriptMan->EndScripts();
        break;
    case kObjNotifyLoad:
        if (msg & kDBMission)
            LoadModules((ITagFile *)data);
        break;
    case kObjNotifySave:
        if (msg & kDBMission)
            SaveModules((ITagFile *)data);
        break;
    }
    cScriptPropBase::Notify(msg, data);
}

// Port: walks the concrete objects once (after a mission's load), so it
// costs nothing per frame.
void cScriptProp::LogSummary()
{
    enum { kMaxMissing = 48 };
    struct sMissing {
        const char *name;
        int objects;
    } missing[kMaxMissing];
    IObjectSystem *objSys = AppGetObj(IObjectSystem);
    IObjectQuery *query, *donors;
    int nMissing = 0, objects = 0, scripts = 0, unknown = 0, i;
    uint j;
    char line[1024];
    size_t used;

    for (query = objSys->Iter(kObjectConcrete); !query->Done(); query->Next()) {
        cArray array;

        for (donors = m_pExemplars->GetAllDonors(query->Object()); !donors->Done(); donors->Next()) {
            if (add_scripts_to_array(donors->Object(), array))
                break;
        }
        SafeRelease(donors);
        if (array.Size() == 0)
            continue;
        ++objects;
        scripts += array.Size();
        for (j = 0; j < array.Size(); ++j) {
            if (m_pScriptMan->GetClass(array[j]) != NULL)
                continue;
            for (i = 0; i < nMissing && strcmp(missing[i].name, array[j]) != 0; ++i) {
            }
            if (i < nMissing) {
                ++missing[i].objects;
            } else if (nMissing < kMaxMissing) {
                missing[nMissing].name = array[j];
                missing[nMissing].objects = 1;
                ++nMissing;
            } else {
                ++unknown;
            }
        }
    }
    SafeRelease(query);
    SafeRelease(objSys);
    used = (size_t)snprintf(line, sizeof(line), "scripts: %d objects carry %d scripts; %d classes missing:", objects,
                            scripts, nMissing);
    for (i = 0; i < nMissing && used < sizeof(line); ++i)
        used += (size_t)snprintf(line + used, sizeof(line) - used, " %s x%d", missing[i].name, missing[i].objects);
    if (unknown != 0 && used < sizeof(line))
        snprintf(line + used, sizeof(line) - used, " (+%d more)", unknown);
    ThiefLogAlways("%s", line);
}

// Dromed.exe 0x0044CB00
void CreateScriptProp(void)
{
    char path[256];
    IDataOps *ops = new cScriptOps;
    IPropertyStore *store = CreateGenericPropertyStore(kPropertyImplSparseHash, ops);
    cScriptProp *prop = new cScriptProp(&kScriptDesc, store);
    IScriptMan *scriptMan;

    ops->Release();
    SafeRelease(store);
    // The property manager keeps it.
    SafeRelease(prop);
    // InitScriptReactions(): left out (act/react).
    memset(path, 0, sizeof(path));
    config_get_raw("script_module_path", path, sizeof(path));
    DatapathAdd(&s_ScriptPath, path);
    scriptMan = AppGetObj(IScriptMan);
    scriptMan->SetModuleDatapath(&s_ScriptPath);
    SafeRelease(scriptMan);
}

void ScriptPropLogSummary(void)
{
    if (cScriptProp::TheProp != NULL)
        cScriptProp::TheProp->LogSummary();
}
