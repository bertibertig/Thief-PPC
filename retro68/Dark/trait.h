// Thief PPC: src\object\trait.h and traitbas.h: a trait, the inheritance
// of one property (or link) over the archetype and metaproperty
// hierarchy, made by ITraitManager::CreateTrait. The trait system is
// critical-path step 1.5.
#ifndef TRAIT_H
#define TRAIT_H

#include "objquery.h"

DECLARE_LG_GUID(IID_ITrait);

// 0x24 bytes.
struct sTraitDesc {
    char name[32];
    ulong flags;
};

enum {
    kTraitUninherited = 0x01,   // the object's own value only
    kTraitUncached = 0x02
};

typedef int (*TraitPredicate)(ObjID obj, void *data);
struct sTraitPredicate {
    TraitPredicate func;        // does obj have the trait intrinsically?
    void *data;
};

// The trait manager's hierarchy listener message.
struct sHierarchyMsg {
    int kind;
    ObjID obj;
    ObjID donor;
};

// Vtable slots 0x0C..0x24.
struct ITrait : public IUnknown {
    virtual const sTraitDesc *Describe() = 0;
    virtual int PossessedBy(ObjID obj) = 0;
    virtual int IntrinsicTo(ObjID obj) = 0;
    virtual HRESULT Touch(ObjID obj) = 0;
    virtual ObjID GetDonor(ObjID obj) = 0;
    virtual IObjectQuery *GetAllDonors(ObjID obj) = 0;
    virtual IObjectQuery *GetAllHeirs(ObjID obj, eObjConcreteness which) = 0;
};

#endif
