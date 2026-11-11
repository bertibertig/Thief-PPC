// Thief PPC: src\object\propstor.h: where a property keeps its values.
// Vtable order as in DromEd 1.37 (cMixedPropertyStore 0x00687D08).
#ifndef PROPSTOR_H
#define PROPSTOR_H

#include "dataops.h"
#include "propbase.h"

DECLARE_LG_GUID(IID_IPropertyStore);

// Vtable slots 0x0C..0x54.
struct IPropertyStore : public IUnknown {
    virtual const sPropertyStoreDesc *Describe() = 0;
    virtual HRESULT SetID(PropertyID id) = 0;
    virtual sDatum Create(ObjID obj) = 0;                     // the value, made if missing
    virtual HRESULT Delete(ObjID obj) = 0;                    // S_FALSE if it had none
    virtual int Relevant(ObjID obj) = 0;
    virtual int Get(ObjID obj, sDatum *value) = 0;
    virtual HRESULT Set(ObjID obj, sDatum value) = 0;         // S_OK new, S_FALSE replaced
    virtual sDatum Copy(ObjID to, ObjID from) = 0;
    virtual HRESULT Reset() = 0;
    virtual HRESULT IterStart(sPropertyObjIter *iter) = 0;
    virtual int IterNext(sPropertyObjIter *iter, ObjID *obj, sDatum *value) = 0;
    virtual HRESULT IterStop(sPropertyObjIter *iter) = 0;
    virtual int GetCopy(ObjID obj, sDatum *value) = 0;
    virtual HRESULT ReleaseCopy(ObjID obj, sDatum value) = 0;
    virtual HRESULT WriteObj(ObjID obj, IDataOpsFile *file) = 0;
    virtual HRESULT ReadObj(ObjID obj, IDataOpsFile *file, int version) = 0;
    virtual int WriteVersion() = 0;
    virtual IDataOps *GetOps() = 0;
    virtual HRESULT SetOps(IDataOps *ops) = 0;
};

// Dromed.exe 0x004F2900: a store of one of the generic kinds
// (ePropertyImpl), NULL for an unknown one; ops may be NULL.
IPropertyStore *CreateGenericPropertyStore(ePropertyImpl impl, IDataOps *ops);

#endif
