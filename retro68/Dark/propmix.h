// Thief PPC: src\object\propmix.h: a store that keeps concrete objects'
// values in one store and abstract objects' (archetypes) in another; the
// properties flagged kPropertyConcrete get one, with a sparse hash store
// for the abstract side (property.cpp).
#ifndef PROPMIX_H
#define PROPMIX_H

#include "propsto_.h"

// Vtable 0x00687D28 (0x10 bytes: count +4, concrete +8, abstract +0xC).
class cMixedPropertyStore : public cBasePropertyStore {
public:
    cMixedPropertyStore(IPropertyStore *abstract, IPropertyStore *concrete);
    virtual ~cMixedPropertyStore();

    virtual const sPropertyStoreDesc *Describe();
    virtual HRESULT SetID(PropertyID id);
    virtual sDatum Create(ObjID obj);
    virtual HRESULT Delete(ObjID obj);
    virtual int Relevant(ObjID obj);
    virtual int Get(ObjID obj, sDatum *value);
    virtual HRESULT Set(ObjID obj, sDatum value);
    virtual sDatum Copy(ObjID to, ObjID from);
    virtual HRESULT Reset();
    virtual HRESULT IterStart(sPropertyObjIter *iter);
    virtual int IterNext(sPropertyObjIter *iter, ObjID *obj, sDatum *value);
    virtual HRESULT IterStop(sPropertyObjIter *iter);
    virtual int GetCopy(ObjID obj, sDatum *value);
    virtual HRESULT ReleaseCopy(ObjID obj, sDatum value);
    virtual HRESULT WriteObj(ObjID obj, IDataOpsFile *file);
    virtual HRESULT ReadObj(ObjID obj, IDataOpsFile *file, int version);
    virtual int WriteVersion();
    virtual IDataOps *GetOps();
    virtual HRESULT SetOps(IDataOps *ops);

private:
    enum { kConcrete = 0, kAbstract = 1 };

    IPropertyStore *Store(ObjID obj) { return m_pStores[OBJ_IS_CONCRETE(obj) ? kConcrete : kAbstract]; }

    IPropertyStore *m_pStores[2];
};

#endif
