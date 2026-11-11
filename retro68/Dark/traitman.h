// Thief PPC: src\object\traitman.h, traitbas.h and donorq.h: the trait
// manager (archetypes, metaproperties, inheritance; vtable 0x006882E8 in
// Dromed.exe) and the donor query.
#ifndef TRAITMAN_H
#define TRAITMAN_H

#include "trait.h"

DECLARE_LG_GUID(IID_ITraitManager);
DECLARE_LG_GUID(IID_IDonorQuery);

typedef int tMetaPropertyPriority;
typedef tMetaPropertyPriority tDonorPriority;

// A MetaProp link's priority: 0 is the archetype link, positive
// metaproperties come before it, negative ones after. The special values
// ask for a place relative to the links there are.
enum {
    kMPropSpecialPriority = (int)0x80000000,
    kMPropHighestPriority = kMPropSpecialPriority | 1,
    kMPropLowestPriority = kMPropSpecialPriority | 2, // still above the archetype
    kMPropPriorityBelowArchetype = 0x40000000         // with a special value
};

// The DonorType property.
enum {
    kDonorArchetype = 0,
    kDonorMetaProp = 1
};

// sHierarchyMsg::kind.
enum {
    kDonorAdded = 0,
    kDonorRemoved = 1
};

typedef ulong eTraitQueryType;
enum {
    kTraitQueryArchetype = 0,
    kTraitQueryDonors = 1,
    kTraitQueryDescendents = 2,
    kTraitQueryTransitive = 0x80000000,
    kTraitQueryAllArchetypes = kTraitQueryArchetype | kTraitQueryTransitive,
    kTraitQueryAllDonors = kTraitQueryDonors | kTraitQueryTransitive,
    kTraitQueryAllDescendents = kTraitQueryDescendents | kTraitQueryTransitive
};

typedef void *HierarchyListenerData;
typedef void (*HierarchyListenFunc)(const sHierarchyMsg *msg, HierarchyListenerData data);

// Vtable slots 0x0C..0x60.
struct ITraitManager : public IUnknown {
    virtual HRESULT CreateBaseArchetype(const char *name, ObjID *archetype) = 0;
    virtual ObjID CreateArchetype(const char *name, ObjID parent) = 0;
    virtual ObjID CreateConcreteArchetype(const char *name, ObjID parent) = 0;
    virtual ObjID GetArchetype(ObjID obj) = 0;
    virtual HRESULT SetArchetype(ObjID obj, ObjID archetype) = 0;
    virtual int IsArchetype(ObjID obj) = 0;
    virtual ObjID RootMetaProperty() = 0;
    virtual ObjID CreateMetaProperty(const char *name, ObjID parent) = 0;
    virtual int IsMetaProperty(ObjID obj) = 0;
    virtual HRESULT AddObjMetaProperty(ObjID obj, ObjID meta) = 0;
    virtual HRESULT AddObjMetaPropertyPrioritized(ObjID obj, ObjID meta, tMetaPropertyPriority priority) = 0;
    virtual HRESULT RemoveObjMetaProperty(ObjID obj, ObjID meta) = 0;
    virtual HRESULT RemoveObjMetaPropertyPrioritized(ObjID obj, ObjID meta, tMetaPropertyPriority priority) = 0;
    virtual int ObjHasDonor(ObjID obj, ObjID donor) = 0;
    virtual int ObjHasDonorIntrinsically(ObjID obj, ObjID donor) = 0;
    virtual int ObjIsDonor(ObjID donor) = 0;
    virtual IObjectQuery *Query(ObjID obj, eTraitQueryType type) = 0;
    virtual ITrait *CreateTrait(const sTraitDesc *desc, const sTraitPredicate *pred) = 0;
    virtual HRESULT Listen(HierarchyListenFunc func, HierarchyListenerData data) = 0;
    virtual HRESULT AddObject(ObjID obj, ObjID archetype) = 0;
    virtual HRESULT RemoveObject(ObjID obj) = 0;
    virtual HRESULT Notify(eObjNotifyMsg msg, ObjNotifyData data) = 0;
};

HRESULT TraitManagerCreate();

// An object query that also gives each donor's priority (slot 0x18).
struct IDonorQuery : public IObjectQuery {
    virtual tDonorPriority Priority() = 0;
};

#endif
