// Thief PPC: src\object\trait_.h: the trait classes of
// ITraitManager::CreateTrait. A trait is uninherited (the predicate only),
// inherited (a search over the donors) or, the default, cached (the same
// search through the donor cache).
#ifndef TRAIT__H
#define TRAIT__H

#include "trait.h"
#include "trcache.h"

struct ITraitManager;

// 0x2C bytes.
class cBaseTrait : public ITrait {
public:
    cBaseTrait(const sTraitDesc &desc) : m_Desc(desc), m_nRefs(1) {}
    // Port: virtual; 1.37 deletes through cBaseTrait (Release), so the
    // destructors of the subclasses never run.
    virtual ~cBaseTrait() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    // Dromed.exe 0x004F8D20
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

    // Dromed.exe 0x004F9180
    virtual const sTraitDesc *Describe() { return &m_Desc; }
    virtual HRESULT Touch(ObjID) { return S_OK; }

protected:
    sTraitDesc m_Desc; // +0x04

private:
    ulong m_nRefs; // +0x28
};

// Intrinsic by the predicate. 0x34 bytes.
class cPredicateTrait : public cBaseTrait {
public:
    cPredicateTrait(const sTraitDesc &desc, const sTraitPredicate &pred) : cBaseTrait(desc), m_Pred(pred) {}

    // Dromed.exe 0x004F9190
    virtual int IntrinsicTo(ObjID obj) { return m_Pred.func(obj, m_Pred.data); }

private:
    sTraitPredicate m_Pred; // +0x2C
};

// No inheritance (traitman.cpp).
class cUninheritedTrait : public cPredicateTrait {
public:
    cUninheritedTrait(const sTraitDesc &desc, const sTraitPredicate &pred) : cPredicateTrait(desc, pred) {}

    virtual int PossessedBy(ObjID obj) { return IntrinsicTo(obj); }
    virtual ObjID GetDonor(ObjID) { return OBJ_NULL; }
    virtual IObjectQuery *GetAllDonors(ObjID obj);
    virtual IObjectQuery *GetAllHeirs(ObjID, eObjConcreteness) { return CreateEmptyObjectQuery(); }
};

// The donors from a transitive trait manager query. 0x38 bytes.
class cInheritedTrait : public cPredicateTrait {
public:
    cInheritedTrait(const sTraitDesc &desc, const sTraitPredicate &pred);

    virtual int PossessedBy(ObjID obj);
    virtual ObjID GetDonor(ObjID obj);
    virtual IObjectQuery *GetAllDonors(ObjID obj);
    virtual IObjectQuery *GetAllHeirs(ObjID obj, eObjConcreteness which);

protected:
    ITraitManager *m_pTraitMan; // +0x34
};

// The donor search through the donor cache. 0x40 bytes.
class cCachedTrait : public cInheritedTrait {
public:
    cCachedTrait(const sTraitDesc &desc, const sTraitPredicate &pred);

    virtual ObjID GetDonor(ObjID obj);
    virtual IObjectQuery *GetAllDonors(ObjID obj);
    virtual HRESULT Touch(ObjID obj);

private:
    int get_cached_donor(ObjID obj, ObjID *donor);

    TraitID m_ID;           // +0x38
    IDonorCache *m_pCache;  // +0x3C
};

#endif
