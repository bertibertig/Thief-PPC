// Thief PPC: x:\prj\tech\libsrc\inputbnd\inputbnd.cpp (Dromed.exe module
// inputbnd.obj), the input binder: IInputBinder as a member of the
// application aggregate. It owns the variable manager and one input
// mapper per context bit (created on SetContext); every call first makes
// them the globals the mapper and the manager use.

#include <stdio.h>
#include <string.h>

#include "aggmemb.h"
#include "ibmapper.h"
#include "ibvarman.h"

// Dromed.exe 0x0069A8D8
extern "C" const GUID IID_IInputBinder = { 0xF30100F3, 0x7C73, 0x13C2,
                                           { 0x83, 0x48, 0x00, 0xAA, 0x00, 0xA8, 0x2B, 0x51 } };

class cInputBinder : public IInputBinder {
public:
    cInputBinder(IUnknown *outer);

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual char *Init(IB_var *vars, char *bndFile);
    virtual char *Term();
    virtual void GetHandler(tBindHandler *handler);
    virtual void SetValidEvents(ulong mask);
    virtual char *ProcessCmd(char *cmd);
    virtual void TrapBind(char *cmd, tTrapBindFilter filter, tTrapBindPostFunc post, void *data);
    virtual char *Update();
    virtual void PollAllKeys();
    virtual void RegisterJoyProcObj(void *proc);
    virtual char *LoadBndFile(char *file, ulong context, char *prefix);
    virtual char *SaveBndFile(char *file, char *header);
    virtual int VarSet(IB_var *vars);
    virtual int VarSetn(IB_var *vars, long count);
    virtual char *VarUnset(char **names, int user);
    virtual char *VarUnsetn(char **names, long count, int user);
    virtual char *VarUnsetAll();
    virtual int SetContext(ulong context, int poll);
    virtual void GetContext(ulong *context);
    virtual void SetMasterAggregation(tBindAggCallback agg);
    virtual void SetMasterProcessCallback(tBindProcCallback proc);
    virtual char *GetControlFromCmdStart(char *cmd, char *buf);
    virtual char *GetControlFromCmdNext(char *buf);
    virtual void SetResPath(char *path);
    virtual char *DecomposeControl(char *control, char (*controls)[32], long *count);

private:
    void SetGlobObjs();
    cIBInputMapper *Mapper() { return m_mappers[m_cur]; }

    static HRESULT ControlRelease(void *binder)
    {
        delete (cInputBinder *)binder;
        return S_OK;
    }

    IUnknown *m_pOuter;                       // +0x04
    cIBVariableManager *m_varman;             // +0x10
    cIBInputMapper *m_mappers[MAX_CONTEXTS];  // +0x14
    int m_cur;                                // +0x94: the current context's bit index
};

// Dromed.exe 0x0063AA20
void cInputBinder::SetGlobObjs()
{
    g_IB_variable_manager = m_varman;
    g_IB_input_mapper = Mapper();
}

// Dromed.exe 0x0063AA40 (_CreateInputBinder)
cInputBinder::cInputBinder(IUnknown *outer) : m_pOuter(outer), m_varman(NULL), m_cur(0)
{
    sAggAddInfo info;

    memset(m_mappers, 0, sizeof(m_mappers));
    if (outer != NULL) {
        memset(&info, 0, sizeof(info));
        info.pID = &IID_IInputBinder;
        info.pszName = "IID_IInputBinder";
        info.pAggregated = this;
        info.pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, NULL, NULL, NULL);
        info.controlPriority = 0x4000;
        info.pControlConstraints = NULL;
        AddToAggregate(outer, &info, 1);
        info.pControl->Release();
    }
}

HRESULT _CreateInputBinder(REFIID id, IInputBinder **binder, IUnknown *outer)
{
    *binder = new cInputBinder(outer);
    return *binder != NULL ? S_OK : E_FAIL;
}

// Dromed.exe 0x0063AAE0: the variable manager, the mapper of context 1,
// then the variables and the .bnd file if given.
char *cInputBinder::Init(IB_var *vars, char *bndFile)
{
    m_varman = new cIBVariableManager();
    memset(m_mappers, 0, sizeof(m_mappers));
    m_mappers[0] = new cIBInputMapper();
    m_mappers[0]->m_context = 1;
    m_cur = 0;
    if (vars != NULL)
        VarSet(vars);
    if (bndFile != NULL)
        LoadBndFile(bndFile, 0, NULL);
    return NULL;
}

// Dromed.exe 0x0063AB70
char *cInputBinder::Term()
{
    int i;

    delete m_varman;
    m_varman = NULL;
    for (i = 0; i < MAX_CONTEXTS; ++i) {
        delete m_mappers[i];
        m_mappers[i] = NULL;
    }
    return NULL;
}

// Dromed.exe 0x0063ABC0
void cInputBinder::GetHandler(tBindHandler *handler)
{
    SetGlobObjs();
    *handler = cIBInputMapper::InputBindingHandler;
}

// Dromed.exe 0x0063ABE0
void cInputBinder::SetValidEvents(ulong mask)
{
    SetGlobObjs();
    g_IB_input_mapper->m_valid_events = mask;
}

// Dromed.exe 0x0063AC00
char *cInputBinder::ProcessCmd(char *cmd)
{
    SetGlobObjs();
    return m_varman->Cmd(cmd, FALSE);
}

// Dromed.exe 0x0063AC20
void cInputBinder::TrapBind(char *cmd, tTrapBindFilter filter, tTrapBindPostFunc post, void *data)
{
    SetGlobObjs();
    g_IB_input_mapper->TrapBind(cmd, filter, post, data);
}

// Dromed.exe 0x0063AC50
char *cInputBinder::Update()
{
    SetGlobObjs();
    return NULL;
}

// Dromed.exe 0x0063AC60
void cInputBinder::PollAllKeys()
{
    SetGlobObjs();
    g_IB_input_mapper->PollAllKeys();
}

// Dromed.exe 0x0063AC80
void cInputBinder::RegisterJoyProcObj(void *proc)
{
    SetGlobObjs();
    g_IB_input_mapper->m_joyproc = (cIBJoyAxisProcess *)proc;
}

// Dromed.exe 0x0063ACA0: into each context of the mask that has a mapper
// (only the lines with prefix when given); context 0 runs "loadbnd
// <file>" in the current one.
char *cInputBinder::LoadBndFile(char *file, ulong context, char *prefix)
{
    char cmd[128];
    int cur = m_cur, bit;

    strcpy(cmd, "loadbnd ");
    strcat(cmd, file);
    SetGlobObjs();
    if (context == 0)
        return m_varman->Cmd(cmd, FALSE);
    for (bit = 0; context != 0; ++bit, context >>= 1)
        if ((context & 1) && m_mappers[bit] != NULL) {
            SetContext(1UL << bit, TRUE);
            m_varman->LoadBnd(file, prefix);
        }
    SetContext(1UL << cur, TRUE);
    return NULL;
}

// Dromed.exe 0x0063ADB0
char *cInputBinder::SaveBndFile(char *file, char *header)
{
    SetGlobObjs();
    g_IB_input_mapper->SaveBnd(file, header);
    return NULL;
}

// Dromed.exe 0x0063ADE0
int cInputBinder::VarSet(IB_var *vars)
{
    SetGlobObjs();
    return m_varman->VarSet(vars, FALSE);
}

// Dromed.exe 0x0063AE00
int cInputBinder::VarSetn(IB_var *vars, long count)
{
    SetGlobObjs();
    return m_varman->VarSet(vars, count, TRUE);
}

// Dromed.exe 0x0063AE30
char *cInputBinder::VarUnset(char **names, int user)
{
    SetGlobObjs();
    return m_varman->VarUnset(names, user);
}

// Dromed.exe 0x0063AE60
char *cInputBinder::VarUnsetn(char **names, long count, int user)
{
    SetGlobObjs();
    return m_varman->VarUnset(names, count, user);
}

// Dromed.exe 0x0063AE90
char *cInputBinder::VarUnsetAll()
{
    return m_varman->VarUnsetAll();
}

// Dromed.exe 0x0063AEA0: one context bit; a new one gets its mapper, an
// existing one is entered with its keys up (poll: the held keys' commands
// are sent again).
int cInputBinder::SetContext(ulong context, int poll)
{
    int bit;

    if ((ulong)Mapper()->m_context == context)
        return TRUE;
    if (context == 0 || (context & (0 - context)) != context)
        return FALSE;
    for (bit = 0; !(context & 1); context >>= 1)
        ++bit;
    m_cur = bit;
    if (m_mappers[bit] == NULL) {
        m_mappers[bit] = new cIBInputMapper();
        m_mappers[bit]->m_context = 1 << bit;
        SetGlobObjs();
        return TRUE;
    }
    m_mappers[bit]->m_mod_states = 0;
    SetGlobObjs();
    if (poll)
        PollAllKeys();
    else
        g_IB_input_mapper->FlushKeys();
    return TRUE;
}

// Dromed.exe 0x0063AF90
void cInputBinder::GetContext(ulong *context)
{
    *context = Mapper()->m_context;
}

// Dromed.exe 0x0063AFB0
void cInputBinder::SetMasterAggregation(tBindAggCallback agg)
{
    SetGlobObjs();
    m_varman->SetMasterAggregation(agg);
}

// Dromed.exe 0x0063AFD0
void cInputBinder::SetMasterProcessCallback(tBindProcCallback proc)
{
    SetGlobObjs();
    m_varman->SetMasterProcessCallback(proc);
}

// Dromed.exe 0x0063AFF0
char *cInputBinder::GetControlFromCmdStart(char *cmd, char *buf)
{
    SetGlobObjs();
    return Mapper()->GetControlFromCmdStart(cmd, buf);
}

// Dromed.exe 0x0063B020
char *cInputBinder::GetControlFromCmdNext(char *buf)
{
    SetGlobObjs();
    return Mapper()->GetControlFromCmdNext(buf);
}

// Dromed.exe 0x0063B050
void cInputBinder::SetResPath(char *path)
{
    SetGlobObjs();
    m_varman->SetBndSearchPath(path);
}

// Dromed.exe 0x0063B070
char *cInputBinder::DecomposeControl(char *control, char (*controls)[32], long *count)
{
    SetGlobObjs();
    return Mapper()->DecomposeControl(control, controls, count);
}
