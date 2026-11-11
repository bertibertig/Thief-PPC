// Thief PPC: x:\prj\tech\libsrc\comtools\genagg.cpp, the generic COM
// aggregate. The application aggregate (appcore) is one: every engine
// subsystem adds its interface and a control object, and the aggregate
// answers QueryInterface for all of them. Members hand their reference
// counting to the aggregate, so a QueryInterface on it AddRefs the
// aggregate, not the member.

#include "aggmemb.h"
#include "interset.h"
#include "pguidset.h"

static const char kFile[] = "x:\\prj\\tech\\libsrc\\comtools\\genagg.cpp";

DEFINE_LG_GUID(IID_IUnknown, 0);
extern "C" const GUID GUID_NULL = { 0, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } };
DEFINE_LG_GUID(IID_IAggregate, 10);
DEFINE_LG_GUID(IID_IAggregateMemberControl, 11);

// A control of the list (0x1C bytes in the original, with a name).
struct sControlEntry : public sPriGuidSetEntry {
    IUnknown *pControl;
    char *pszName;
};

// m_fState
enum {
    kInitializing = 1,
    kInitialized = 2,
    kEnding = 4,
    kEnded = 8
};

class cGenericAggregate : public IAggregate {
public:
    cGenericAggregate(const char *name, int fUseTable);
    virtual ~cGenericAggregate();

    virtual HRESULT QueryInterface(REFIID id, void **object);
    virtual ULONG AddRef();
    virtual ULONG Release();
    virtual HRESULT Add(const sAggAddInfo *infos, uint count);
    virtual HRESULT Init();
    virtual HRESULT End();
    virtual int ReleaseAll();
    virtual void BeginSelfReference();
    virtual void EndSelfReference();

private:
    int AddToAggregate(const sAggAddInfo &info);
    int AddToControlList(const sAggAddInfo &info);
    // QueryInterface of entry i's control for IAggregateMemberControl.
    IAggregateMemberControl *Control(uint i);

    ulong m_nRefs;                                   // +0x04
    int m_nSelfReferencing;                          // +0x08
    ulong m_nSelfRefs;                               // +0x0C
    uint m_fState;                                   // +0x10
    cInterfaceTable m_Interfaces;                    // +0x14
    cDynArray<sPriGuidSetEntry *> m_Controls;        // +0x28
    cDynArray<sAbsoluteConstraint> m_Constraints;    // +0x30
    char *m_pszName;                                 // +0x38
};

// Dromed.exe 0x005D9C70
IAggregate *CreateGenericAggregate(const char *name, int fUseTable)
{
    return new cGenericAggregate(name, fUseTable);
}

// Dromed.exe 0x005D9CA0
void AddToAggregate(IUnknown *outer, const sAggAddInfo *infos, uint count)
{
    IAggregate *aggregate = NULL;

    if (outer == NULL || outer->QueryInterface(&IID_IAggregate, (void **)&aggregate) != S_OK)
        aggregate = NULL;
    if (aggregate == NULL) {
        CriticalMsg("Expected but did not find support for aggregation", kFile, 0x26);
        return;
    }
    aggregate->Add(infos, count);
    aggregate->Release();
}

// Dromed.exe 0x005D9EC0
cGenericAggregate::cGenericAggregate(const char *name, int)
    : m_nRefs(1), m_nSelfReferencing(0), m_nSelfRefs(0), m_fState(0), m_pszName(NULL)
{
    if (name != NULL) {
        m_pszName = (char *)malloc(strlen(name) + 1);
        strcpy(m_pszName, name);
    }
}

// Dromed.exe 0x005D9F50
cGenericAggregate::~cGenericAggregate()
{
    if (m_nSelfReferencing != 0 || m_Controls.Size() != 0)
        CriticalMsg("An aggregate was not cleaned up properly", kFile, 0xE1);
    free(m_pszName);
}

// Dromed.exe 0x005D9FD0
HRESULT cGenericAggregate::QueryInterface(REFIID id, void **object)
{
    cInterfaceInfo *info;

    if (m_fState & kEnded)
        CriticalMsg("cGenericAggregate use after End()", kFile, 0xEB);
    *object = NULL;
    if (IsEqualGUID(id, &IID_IAggregate) || IsEqualGUID(id, &IID_IUnknown)) {
        *object = this;
    } else {
        info = m_Interfaces.Search(id);
        if (info != NULL)
            *object = info->pUnknown;
    }
    if (*object == NULL)
        return E_NOINTERFACE;
    AddRef();
    return S_OK;
}

// Dromed.exe 0x005DA0D0: references taken while the aggregate refers to
// itself (Init, End) are counted apart.
ULONG cGenericAggregate::AddRef()
{
    if (m_fState & kEnded)
        CriticalMsg("cGenericAggregate use after End()", kFile, 0x10A);
    if (m_nSelfReferencing == 0)
        return ++m_nRefs;
    return ++m_nSelfRefs;
}

// Dromed.exe 0x005DA110: the last reference deletes the interface table,
// releases the controls from the last one and deletes the aggregate.
ULONG cGenericAggregate::Release()
{
    sControlEntry *entry;
    int i;

    if (m_nSelfReferencing != 0)
        return --m_nSelfRefs;
    if (m_nRefs == 0)
        CriticalMsg("cGenericAggregate::Release() past zero", kFile, 0x11C);
    if (--m_nRefs != 0)
        return m_nRefs;
    m_Interfaces.DestroyAll();
    m_Interfaces.SetEmpty();
    for (i = (int)m_Controls.Size() - 1; i >= 0; --i) {
        entry = (sControlEntry *)m_Controls[i];
        entry->pControl->Release();
        m_Controls.DeleteItem(i);
        free(entry->pszName);
        delete entry;
    }
    delete this;
    return 0;
}

// Dromed.exe 0x005DA2B0
HRESULT cGenericAggregate::Add(const sAggAddInfo *infos, uint count)
{
    uint i;

    if (m_fState & (kInitializing | kInitialized))
        CriticalMsg("cGenericAggregate::Add() after Connect", kFile, 0x13B);
    for (i = 0; i < count; ++i) {
        if (infos[i].pAggregated != NULL && !AddToAggregate(infos[i]))
            return E_FAIL;
        if (infos[i].pControl != NULL && !AddToControlList(infos[i]))
            return E_FAIL;
    }
    return S_OK;
}

IAggregateMemberControl *cGenericAggregate::Control(uint i)
{
    IAggregateMemberControl *control = NULL;
    IUnknown *unknown = ((sControlEntry *)m_Controls[i])->pControl;

    if (unknown->QueryInterface(&IID_IAggregateMemberControl, (void **)&control) != S_OK)
        return NULL;
    return control;
}

// Dromed.exe 0x005DA330: sort the controls, then Connect all of them
// (the aggregate referring to itself), PostConnect all, Init all.
HRESULT cGenericAggregate::Init()
{
    IAggregateMemberControl *control;
    uint n, i;

    if (m_fState & (kInitializing | kInitialized))
        CriticalMsg("cGenericAggregate double initialization", kFile, 0x150);
    if (m_fState & kEnded)
        CriticalMsg("cGenericAggregate use after End()", kFile, 0x151);
    cPriGuidSetBase::Sort(m_Controls, m_Constraints.AsPointer(), m_Constraints.Size());

    n = m_Controls.Size();
    m_fState |= kInitializing;
    BeginSelfReference();
    for (i = 0; i < n; ++i) {
        if ((control = Control(i)) != NULL) {
            control->Connect();
            control->Release();
        }
    }
    EndSelfReference();
    m_fState &= ~kInitializing;
    for (i = 0; i < n; ++i) {
        if ((control = Control(i)) != NULL) {
            control->PostConnect();
            control->Release();
        }
    }
    for (i = 0; i < n; ++i) {
        if ((control = Control(i)) != NULL) {
            control->Init();
            control->Release();
        }
    }
    m_fState |= kInitialized;
    return S_OK;
}

// Dromed.exe 0x005DA570: End from the last control to the first, then
// Disconnect in the same order.
HRESULT cGenericAggregate::End()
{
    IAggregateMemberControl *control;
    int i, last;

    if (m_fState & (kEnding | kEnded))
        CriticalMsg("cGenericAggregate double End()", kFile, 0x197);
    if (m_Controls.Size() != 0) {
        last = (int)m_Controls.Size() - 1;
        for (i = last; i >= 0; --i) {
            if ((control = Control(i)) != NULL) {
                control->End();
                control->Release();
            }
        }
        m_fState |= kEnding;
        BeginSelfReference();
        for (i = last; i >= 0; --i) {
            if ((control = Control(i)) != NULL) {
                control->Disconnect();
                control->Release();
            }
        }
        EndSelfReference();
        m_fState &= ~kEnding;
    }
    m_fState |= kEnded;
    if (m_nSelfRefs != 0)
        CriticalMsg("Mismatch of self references in aggregate", kFile, 0x1BC);
    return S_OK;
}

// Dromed.exe 0x005DA6A0: drop every outside reference at once.
int cGenericAggregate::ReleaseAll()
{
    int refs = (int)m_nRefs;

    m_nRefs = 1;
    Release();
    return refs;
}

// Dromed.exe 0x005DA6C0
void cGenericAggregate::BeginSelfReference()
{
    ++m_nSelfReferencing;
}

// Dromed.exe 0x005DA6D0
void cGenericAggregate::EndSelfReference()
{
    if (--m_nSelfReferencing < 0)
        CriticalMsg("Inconsistent self referencing bracketing", kFile, 0x1E5);
}

// Dromed.exe 0x005DA700: the interface table does not hold a reference.
int cGenericAggregate::AddToAggregate(const sAggAddInfo &info)
{
    cInterfaceInfo *entry;

    if (info.pID == NULL) {
        CriticalMsg("Must supply a unique identifier in aggregate", kFile, 0x1EF);
        return FALSE;
    }
    if (m_Interfaces.Search(info.pID) != NULL)
        CriticalMsg("Aggregate already has an implementation of interface", kFile, 0x1F0);
    entry = new cInterfaceInfo;
    entry->pID = info.pID;
    entry->pUnknown = info.pAggregated;
    m_Interfaces.Insert(entry);
    return TRUE;
}

// Dromed.exe 0x005DA800: the control (AddRef'd) with its priority, and
// the member's constraints turned into absolute ones.
int cGenericAggregate::AddToControlList(const sAggAddInfo &info)
{
    sControlEntry *entry;
    const sRelativeConstraint *constraint;
    sAbsoluteConstraint absolute;

    if (info.pControl == NULL)
        return TRUE;
    info.pControl->AddRef();
    entry = new sControlEntry;
    entry->pID = info.pID != NULL ? info.pID : &IID_IUnknown;
    entry->priority = info.controlPriority;
    entry->pControl = info.pControl;
    entry->pszName = NULL;
    if (info.pszName != NULL) {
        entry->pszName = (char *)malloc(strlen(info.pszName) + 1);
        strcpy(entry->pszName, info.pszName);
    }
    m_Controls.Append(entry);
    if (info.pControlConstraints != NULL && info.pID == NULL)
        CriticalMsg("Must supply a unique identifier for constraints", kFile, 0x205);
    if (info.pControlConstraints == NULL || info.pID == NULL)
        return TRUE;
    for (constraint = info.pControlConstraints; constraint->kind != kNullConstraint; ++constraint) {
        if (constraint->kind == kConstrainBefore) {
            absolute.pFirst = info.pID;
            absolute.pSecond = constraint->pID;
        } else {
            absolute.pFirst = constraint->pID;
            absolute.pSecond = info.pID;
        }
        m_Constraints.Append(absolute);
    }
    return TRUE;
}

// cComplexAggregateControlWrapper::cComplexAggregateControl: forwards the
// control calls to the functions it was made with (0x28 bytes).
class cComplexAggregateControl : public IAggregateMemberControl {
public:
    cComplexAggregateControl(void *object, tAggControlFn release, tAggControlFn connect,
                             tAggControlFn postConnect, tAggControlFn init, tAggControlFn end,
                             tAggControlFn disconnect)
        : m_nRefs(1), m_pObject(object), m_pfnRelease(release), m_pfnConnect(connect),
          m_pfnPostConnect(postConnect), m_pfnInit(init), m_pfnEnd(end), m_pfnDisconnect(disconnect)
    {
    }
    virtual ~cComplexAggregateControl() {}

    // Dromed.exe 0x005D9DB0
    virtual HRESULT QueryInterface(REFIID id, void **object)
    {
        if (IsEqualGUID(id, &IID_IAggregateMemberControl) || IsEqualGUID(id, &IID_IUnknown)) {
            *object = this;
            AddRef();
            return S_OK;
        }
        *object = NULL;
        return E_NOINTERFACE;
    }
    // Dromed.exe 0x005D9E10
    virtual ULONG AddRef() { return ++m_nRefs; }
    // Dromed.exe 0x005D9E20
    virtual ULONG Release()
    {
        if (--m_nRefs != 0)
            return m_nRefs;
        if (m_pfnRelease != NULL)
            m_pfnRelease(m_pObject);
        delete this;
        return 0;
    }
    // Dromed.exe 0x005D9D10..0x005D9D90
    virtual HRESULT Connect() { return m_pfnConnect != NULL ? m_pfnConnect(m_pObject) : S_OK; }
    virtual HRESULT PostConnect() { return m_pfnPostConnect != NULL ? m_pfnPostConnect(m_pObject) : S_OK; }
    virtual HRESULT Init() { return m_pfnInit != NULL ? m_pfnInit(m_pObject) : S_OK; }
    virtual HRESULT End() { return m_pfnEnd != NULL ? m_pfnEnd(m_pObject) : S_OK; }
    virtual HRESULT Disconnect() { return m_pfnDisconnect != NULL ? m_pfnDisconnect(m_pObject) : S_OK; }

private:
    ulong m_nRefs;
    void *m_pObject;
    tAggControlFn m_pfnRelease, m_pfnConnect, m_pfnPostConnect, m_pfnInit, m_pfnEnd, m_pfnDisconnect;
};

// Dromed.exe 0x005D9E60
IUnknown *CreateComplexAggregateControl(void *pObject, tAggControlFn pfnRelease, tAggControlFn pfnConnect,
                                        tAggControlFn pfnPostConnect, tAggControlFn pfnInit,
                                        tAggControlFn pfnEnd, tAggControlFn pfnDisconnect)
{
    return new cComplexAggregateControl(pObject, pfnRelease, pfnConnect, pfnPostConnect, pfnInit, pfnEnd,
                                        pfnDisconnect);
}
