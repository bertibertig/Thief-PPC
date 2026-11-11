// Thief PPC: src\object\trcache.h: the donor cache, which remembers for
// (object, trait) the donor a trait search found and the direct donor it
// came through. An aggregate member of its own (IID_IDonorCache).
#ifndef TRCACHE_H
#define TRCACHE_H

#include "objquery.h"
#include "trait.h"

DECLARE_LG_GUID(IID_IDonorCache);

typedef ulong TraitID;
#define FLUSH_ALL_TRAITS ((TraitID)-1)
#define FLUSH_ALL_OBJS OBJ_NULL

enum eDonorCacheFlags {
    kDonorCacheSpew = 1 << 0,
    kDonorCachePermitConcrete = 1 << 1, // cache concrete objects too
    kDonorCacheLoading = 1 << 2         // a database load is running: no caching
};

struct sDonorCacheParams {
    ulong max_entries;
    ulong flags;
};

// 0x18 bytes.
struct sDonorCacheStats {
    ulong adds;
    ulong drops;
    ulong hits;
    ulong misses;
    ulong overwrites;
    ulong flushes;
};

// Vtable slots 0x0C..0x3C.
struct IDonorCache : public IUnknown {
    // A new trait ID for desc (from 1).
    virtual TraitID NewTrait(const sTraitDesc *desc) = 0;
    virtual HRESULT SetDonor(ObjID obj, TraitID trait, ObjID donor, ObjID through) = 0;
    virtual int GetDonor(ObjID obj, TraitID trait, ObjID *donor, ObjID *through) = 0;
    virtual HRESULT Clear() = 0;
    // FLUSH_ALL_OBJS and FLUSH_ALL_TRAITS are wildcards.
    virtual HRESULT Flush(ObjID obj, TraitID trait) = 0;
    virtual HRESULT FlushObjSet(IObjectQuery *objs, TraitID trait) = 0;
    virtual HRESULT SetParams(const sDonorCacheParams *params) = 0;
    virtual HRESULT GetParams(sDonorCacheParams *params) = 0;
    virtual HRESULT GetTotalStats(sDonorCacheStats *stats) = 0;
    virtual HRESULT GetStatsByTrait(TraitID trait, sDonorCacheStats *stats) = 0;
    virtual HRESULT GetByTraitName(const char *name, sDonorCacheStats *stats) = 0;
    virtual HRESULT GetMaxID() = 0;
    virtual HRESULT GetCacheEntries() = 0;
};

void DonorCacheCreate();

#endif
