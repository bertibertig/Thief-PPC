// Thief PPC: src\object\traitma_.h: the trait manager (0x3C bytes). The
// hierarchy is the MetaProp relation: an object's archetype link has
// priority 0, its metaproperties positive (searched before the
// archetype) or negative priorities. The DonorType property marks the
// donors, SymName names them.
#ifndef TRAITMA__H
#define TRAITMA__H

#include "dynarray.h"
#include "iobjsys.h"
#include "propface.h"
#include "relation.h"
#include "traitman.h"
#include "trcache.h"

class cTraitManager : public ITraitManager {
public:
    cTraitManager(IUnknown *outer);
    virtual ~cTraitManager();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual HRESULT CreateBaseArchetype(const char *name, ObjID *archetype);
    virtual ObjID CreateArchetype(const char *name, ObjID parent);
    virtual ObjID CreateConcreteArchetype(const char *name, ObjID parent);
    virtual ObjID GetArchetype(ObjID obj);
    virtual HRESULT SetArchetype(ObjID obj, ObjID archetype);
    virtual int IsArchetype(ObjID obj);
    // Dromed.exe 0x004FA570
    virtual ObjID RootMetaProperty() { return m_MetaPropArchetype; }
    virtual ObjID CreateMetaProperty(const char *name, ObjID parent);
    virtual int IsMetaProperty(ObjID obj);
    virtual HRESULT AddObjMetaProperty(ObjID obj, ObjID meta);
    virtual HRESULT AddObjMetaPropertyPrioritized(ObjID obj, ObjID meta, tMetaPropertyPriority priority);
    virtual HRESULT RemoveObjMetaProperty(ObjID obj, ObjID meta);
    virtual HRESULT RemoveObjMetaPropertyPrioritized(ObjID obj, ObjID meta, tMetaPropertyPriority priority);
    virtual int ObjHasDonor(ObjID obj, ObjID donor);
    virtual int ObjHasDonorIntrinsically(ObjID obj, ObjID donor);
    virtual int ObjIsDonor(ObjID donor);
    virtual IObjectQuery *Query(ObjID obj, eTraitQueryType type); // traitq.cpp
    virtual ITrait *CreateTrait(const sTraitDesc *desc, const sTraitPredicate *pred);
    virtual HRESULT Listen(HierarchyListenFunc func, HierarchyListenerData data);
    virtual HRESULT AddObject(ObjID obj, ObjID archetype);
    virtual HRESULT RemoveObject(ObjID obj);
    virtual HRESULT Notify(eObjNotifyMsg msg, ObjNotifyData data);

private:
    struct sListener {
        HierarchyListenFunc func;
        HierarchyListenerData data;
    };

    HRESULT Init();
    HRESULT End();
    void SendListenMessage(int kind, ObjID obj, ObjID donor);
    int RemoveArchetypeLinks(ObjID obj, ObjID archetype);
    void AddArchetypeLink(ObjID obj, ObjID archetype);
    static void MetaPropListener(sRelationListenMsg *msg, void *data);

    // Dromed.exe 0x004FA410
    static HRESULT ControlInit(void *man) { return ((cTraitManager *)man)->Init(); }
    // Dromed.exe 0x004FA430
    static HRESULT ControlEnd(void *man) { return ((cTraitManager *)man)->End(); }
    // Dromed.exe 0x004FA460
    static HRESULT ControlRelease(void *man)
    {
        delete (cTraitManager *)man;
        return S_OK;
    }

    IUnknown *m_pOuter;                 // +0x04
    cDynArray<ITrait *> m_Traits;       // +0x14, 0: the empty trait
    cDynArray<sListener> m_Listeners;   // +0x1C
    IIntProperty *m_pDonorType;         // +0x24
    IInvStringProperty *m_pSymName;     // +0x28
    ObjID m_MetaPropArchetype;          // +0x2C
    IRelation *m_pMetaProps;            // +0x30
    IObjectSystem *m_pObjSys;           // +0x34
    IDonorCache *m_pCache;              // +0x38
};

#endif
