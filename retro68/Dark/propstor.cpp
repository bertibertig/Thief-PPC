// Thief PPC: src\object\propstor.cpp: the generic stores, whose data ops
// the property sets after making them.

#include "propbool.h"
#include "prophash.h"
#include "proplist.h"
#include "propsprs.h"

cObjPropDatumHashTable *cObjPropDatumHashTable::DB;

typedef cGenericPropertyStore<cListPropertyStore<cDelegatingDataOps> > cGenericListPropertyStore;
typedef cGenericPropertyStore<cHashPropertyStore<cDelegatingDataOps> > cGenericHashPropertyStore;
typedef cGenericPropertyStore<cSparseHashPropertyStore<cDelegatingDataOps> > cGenericSparseHashPropertyStore;
typedef cGenericPropertyStore<cArrayPropertyStore<cDelegatingDataOps> > cGenericArrayPropertyStore;

// Dromed.exe 0x004F2900
IPropertyStore *CreateGenericPropertyStore(ePropertyImpl impl, IDataOps *ops)
{
    IPropertyStore *store;

    switch (impl) {
    case kPropertyImplBoolean:
        store = new cBoolPropertyStore(gMinObjID, gMaxObjID);
        break;
    case kPropertyImplLlist:
        store = new cGenericListPropertyStore;
        break;
    case kPropertyImplHash:
        store = new cGenericHashPropertyStore;
        break;
    case kPropertyImplSparseHash:
        store = new cGenericSparseHashPropertyStore;
        break;
    case kPropertyImplBigArray:
        store = new cGenericArrayPropertyStore;
        break;
    default:
        return NULL;
    }
    if (ops != NULL)
        store->SetOps(ops);
    return store;
}
