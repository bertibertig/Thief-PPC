// Thief PPC: src\object\trcache.cpp: the donor cache. In 1.37 an entry
// is 16 bytes (the LRU links, then object, trait, donor and through as
// 16-bit values), found through a hash set on (object, trait); there is
// no per-object index, so flushing an object walks the LRU list. Concrete
// objects are cached only with kDonorCachePermitConcrete, and nothing is
// cached while a database load runs.

#include "trcache.h"

#include "aggmemb.h"
#include "appagg.h"
#include "config.h"
#include "dynarray.h"
#include "hashfns.h"
#include "hashset.h"
#include "thief_platform.h"

#include <string.h>

DEFINE_LG_GUID(IID_IDonorCache, 0x318);

static const char kTrCacheFile[] = "r:\\prj\\campatch\\skup\\campatch\\src\\trcache.cpp";

struct sCacheKey {
    short obj;
    short trait;
};

struct cDonorCacheEntry {
    cDonorCacheEntry *next; // +0x00, LRU: towards the newest
    cDonorCacheEntry *prev; // +0x04
    sCacheKey key;          // +0x08
    short donor;            // +0x0C
    short through;          // +0x0E
};

// HashThing over the 4 bytes of the key as the x86 has them in memory.
struct cCacheKeyHashFns {
    // Dromed.exe 0x004FC5A0
    static uint Hash(const sCacheKey *key)
    {
        uchar bytes[4];

        bytes[0] = (uchar)key->obj;
        bytes[1] = (uchar)((ushort)key->obj >> 8);
        bytes[2] = (uchar)key->trait;
        bytes[3] = (uchar)((ushort)key->trait >> 8);
        return HashThing(bytes, sizeof(bytes));
    }
    // Dromed.exe 0x004FC570
    static int IsEqual(const sCacheKey *a, const sCacheKey *b) { return a->obj == b->obj && a->trait == b->trait; }
};

class cDonorTable : public cHashSet<cDonorCacheEntry *, const sCacheKey *, cCacheKeyHashFns> {
public:
    cDonorTable() : cHashSet<cDonorCacheEntry *, const sCacheKey *, cCacheKeyHashFns>(101) {}

    void SetEmpty() { cHashSetBase::SetEmpty(); }

protected:
    virtual tHashSetKey GetKey(tHashSetNode node) const { return (tHashSetKey) & ((cDonorCacheEntry *)node)->key; }
};

static const sDonorCacheParams kDefaultParams = { 1024, 0 };

class cDonorCache : public IDonorCache {
public:
    cDonorCache(IUnknown *outer);
    virtual ~cDonorCache();

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    virtual TraitID NewTrait(const sTraitDesc *desc);
    virtual HRESULT SetDonor(ObjID obj, TraitID trait, ObjID donor, ObjID through);
    virtual int GetDonor(ObjID obj, TraitID trait, ObjID *donor, ObjID *through);
    virtual HRESULT Clear();
    virtual HRESULT Flush(ObjID obj, TraitID trait);
    virtual HRESULT FlushObjSet(IObjectQuery *objs, TraitID trait);
    virtual HRESULT SetParams(const sDonorCacheParams *params);
    // Dromed.exe 0x004FBF20
    virtual HRESULT GetParams(sDonorCacheParams *params)
    {
        *params = m_Params;
        return S_OK;
    }
    virtual HRESULT GetTotalStats(sDonorCacheStats *stats);
    virtual HRESULT GetStatsByTrait(TraitID trait, sDonorCacheStats *stats);
    virtual HRESULT GetByTraitName(const char *name, sDonorCacheStats *stats);
    virtual HRESULT GetMaxID();
    virtual HRESULT GetCacheEntries();

private:
    HRESULT Init();
    void Add(cDonorCacheEntry *e);
    void Drop(cDonorCacheEntry *e);
    void Touch(cDonorCacheEntry *e);
    void Unlink(cDonorCacheEntry *e);
    void Append(cDonorCacheEntry *e);
    sDonorCacheStats &Stats(TraitID trait, const char *text, int line);

    // Dromed.exe 0x004FB5B0
    static HRESULT ControlInit(void *cache) { return ((cDonorCache *)cache)->Init(); }
    // Dromed.exe 0x004FB5D0
    static HRESULT ControlRelease(void *cache)
    {
        delete (cDonorCache *)cache;
        return S_OK;
    }

    IUnknown *m_pOuter;                          // +0x04
    cDonorCacheEntry *m_pFirst;                  // +0x14, LRU: the oldest
    cDonorCacheEntry *m_pLast;                   // +0x18
    cDonorTable m_Table;                         // +0x1C
    sDonorCacheParams m_Params;                  // +0x48
    TraitID m_NextID;                            // +0x50, unused
    cDynArray<sDonorCacheStats> m_StatsByID;     // +0x54
    cDynArray<const sTraitDesc *> m_TraitDescs;  // +0x5C
    ulong m_nEntries;                            // +0x64
};

// Dromed.exe 0x004FB600: element 0 of the stats and descriptions is a
// blank one, so trait IDs start at 1.
cDonorCache::cDonorCache(IUnknown *outer)
    : m_pOuter(outer), m_pFirst(NULL), m_pLast(NULL), m_Params(kDefaultParams), m_NextID(1), m_nEntries(0)
{
    static const sRelativeConstraint constraints[] = { { kNullConstraint, NULL } };
    sDonorCacheStats blank;
    sAggAddInfo info;

    // Dromed.exe 0x004FB6D0 (clear_stats)
    memset(&blank, 0, sizeof(blank));
    m_TraitDescs.Append(NULL);
    m_StatsByID.Append(blank);
    if (outer != NULL) {
        info.pID = &IID_IDonorCache;
        info.pszName = "IID_IDonorCache";
        info.pAggregated = this;
        info.pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, ControlInit, NULL, NULL);
        info.controlPriority = 0x4000;
        info.pControlConstraints = constraints;
        AddToAggregate(outer, &info, 1);
        info.pControl->Release();
    }
}

// Dromed.exe 0x004FB7D0
cDonorCache::~cDonorCache()
{
    Clear();
}

sDonorCacheStats &cDonorCache::Stats(TraitID trait, const char *text, int line)
{
    if (trait >= m_StatsByID.Size())
        CriticalMsg(text, kTrCacheFile, line);
    return m_StatsByID[trait];
}

// Dromed.exe 0x004FB820
TraitID cDonorCache::NewTrait(const sTraitDesc *desc)
{
    // Port: the new statistics start at zero (1.37 leaves the grown
    // storage as it is).
    sDonorCacheStats blank;

    memset(&blank, 0, sizeof(blank));
    m_StatsByID.Append(blank);
    m_TraitDescs.Append(desc);
    if (m_TraitDescs.Size() != m_StatsByID.Size())
        CriticalMsg("TraitDescs.Size() == StatsByID.Size()", kTrCacheFile, 0x69);
    return m_TraitDescs.Size() - 1;
}

// Dromed.exe 0x004FB8B0
HRESULT cDonorCache::SetDonor(ObjID obj, TraitID trait, ObjID donor, ObjID through)
{
    sCacheKey key;
    cDonorCacheEntry *e;

    if (m_Params.flags & kDonorCacheLoading)
        return S_FALSE;
    if (OBJ_IS_CONCRETE(obj) && !(m_Params.flags & kDonorCachePermitConcrete))
        return S_FALSE;
    key.obj = (short)obj;
    key.trait = (short)trait;
    e = m_Table.Search(&key);
    if (e == NULL) {
        e = new cDonorCacheEntry;
        e->next = e->prev = NULL;
        e->key = key;
        e->donor = (short)donor;
        e->through = (short)through;
        Add(e);
        return S_OK;
    }
    Stats(trait, "id < StatsByID.Size()", 0x88).overwrites++;
    e->donor = (short)donor;
    e->through = (short)through;
    Touch(e);
    return S_OK;
}

// Dromed.exe 0x004FBA20
int cDonorCache::GetDonor(ObjID obj, TraitID trait, ObjID *donor, ObjID *through)
{
    sCacheKey key;
    cDonorCacheEntry *e;

    if (m_Params.flags & kDonorCacheLoading)
        return FALSE;
    if (OBJ_IS_CONCRETE(obj) && !(m_Params.flags & kDonorCachePermitConcrete))
        return FALSE;
    key.obj = (short)obj;
    key.trait = (short)trait;
    e = m_Table.Search(&key);
    if (e != NULL) {
        *donor = e->donor;
        *through = e->through;
        Stats(trait, "trait < StatsByID.Size()", 0xA3).hits++;
        Touch(e);
        return TRUE;
    }
    Stats(trait, "trait < StatsByID.Size()", 0xAB).misses++;
    return FALSE;
}

// Dromed.exe 0x004FBB50: the statistics stay, at zero.
HRESULT cDonorCache::Clear()
{
    cDonorCacheEntry *e;
    sDonorCacheStats blank;
    uint i;

    m_Table.SetEmpty();
    while ((e = m_pFirst) != NULL) {
        Unlink(e);
        delete e;
    }
    m_nEntries = 0;
    memset(&blank, 0, sizeof(blank));
    for (i = 0; i < m_StatsByID.Size(); ++i)
        m_StatsByID[i] = blank;
    return S_OK;
}

// Dromed.exe 0x004FBC20: one entry, or a walk over the LRU list for the
// wildcards; skipped entries of the wildcard walk count a flush for every
// trait ID up to trait.
HRESULT cDonorCache::Flush(ObjID obj, TraitID trait)
{
    cDonorCacheEntry *e, *next;
    sCacheKey key;
    TraitID id;

    if (obj == FLUSH_ALL_OBJS || trait == FLUSH_ALL_TRAITS) {
        for (e = m_pFirst; e != NULL; e = next) {
            next = e->next;
            if (obj != FLUSH_ALL_OBJS && e->key.obj != obj)
                continue;
            if (trait == FLUSH_ALL_TRAITS || (ushort)e->key.trait == trait) {
                Drop(e);
            } else {
                for (id = 1; id <= trait; ++id)
                    m_StatsByID[id].flushes++;
            }
        }
        return S_OK;
    }
    Stats(trait, "trait < StatsByID.Size()", 0xCC).flushes++;
    key.obj = (short)obj;
    key.trait = (short)trait;
    e = m_Table.Search(&key);
    if (e != NULL)
        Drop(e);
    return S_OK;
}

// Dromed.exe 0x004FBD90
HRESULT cDonorCache::FlushObjSet(IObjectQuery *objs, TraitID trait)
{
    uint id;

    if (trait == FLUSH_ALL_TRAITS) {
        for (id = 1; id < m_StatsByID.Size(); ++id)
            m_StatsByID[id].flushes++;
    } else {
        m_StatsByID[trait].flushes++;
    }
    for (; !objs->Done(); objs->Next()) {
        Flush(objs->Object(), trait);
        if (trait != FLUSH_ALL_TRAITS)
            Stats(trait, "trait < StatsByID.Size()", 0x100).flushes--;
    }
    return S_OK;
}

// Dromed.exe 0x004FBEC0: the cache shrinks to max_entries; turning the
// loading flag on empties it.
HRESULT cDonorCache::SetParams(const sDonorCacheParams *params)
{
    ulong wasLoading = m_Params.flags & kDonorCacheLoading;

    m_Params = *params;
    while (m_nEntries > m_Params.max_entries && m_nEntries != 0)
        Drop(m_pFirst);
    if (!wasLoading && (m_Params.flags & kDonorCacheLoading))
        Flush(FLUSH_ALL_OBJS, FLUSH_ALL_TRAITS);
    return S_OK;
}

// Dromed.exe 0x004FBF40
HRESULT cDonorCache::GetTotalStats(sDonorCacheStats *stats)
{
    uint id;

    memset(stats, 0, sizeof(*stats));
    for (id = 1; id < m_StatsByID.Size(); ++id) {
        stats->adds += m_StatsByID[id].adds;
        stats->drops += m_StatsByID[id].drops;
        stats->hits += m_StatsByID[id].hits;
        stats->misses += m_StatsByID[id].misses;
        stats->overwrites += m_StatsByID[id].overwrites;
        stats->flushes += m_StatsByID[id].flushes;
    }
    return S_OK;
}

// Dromed.exe 0x004FC0D0
HRESULT cDonorCache::GetStatsByTrait(TraitID trait, sDonorCacheStats *stats)
{
    if (trait >= m_StatsByID.Size())
        return S_FALSE;
    *stats = m_StatsByID[trait];
    return S_OK;
}

// Dromed.exe 0x004FC130
HRESULT cDonorCache::GetByTraitName(const char *name, sDonorCacheStats *stats)
{
    uint id;

    for (id = 1; id < m_TraitDescs.Size(); ++id) {
        if (strcmp(name, m_TraitDescs[id]->name) == 0) {
            *stats = m_StatsByID[id];
            return S_OK;
        }
    }
    return S_FALSE;
}

// Dromed.exe 0x004FC210
HRESULT cDonorCache::GetMaxID()
{
    ThiefLog("Largest ID is: %d\n", (int)m_StatsByID.Size() - 1);
    return S_OK;
}

// Dromed.exe 0x004FC230
HRESULT cDonorCache::GetCacheEntries()
{
    ThiefLog("Current cache entries: %d\n", (int)m_nEntries);
    return S_OK;
}

void cDonorCache::Unlink(cDonorCacheEntry *e)
{
    if (e->next == NULL)
        m_pLast = e->prev;
    else
        e->next->prev = e->prev;
    if (e->prev == NULL)
        m_pFirst = e->next;
    else
        e->prev->next = e->next;
    e->next = e->prev = NULL;
}

void cDonorCache::Append(cDonorCacheEntry *e)
{
    if (m_pLast == NULL)
        m_pFirst = e;
    else
        m_pLast->next = e;
    e->next = NULL;
    e->prev = m_pLast;
    m_pLast = e;
}

// Dromed.exe 0x004FC250: the oldest entry goes when the cache is full.
void cDonorCache::Add(cDonorCacheEntry *e)
{
    m_Table.Insert(e);
    Append(e);
    ++m_nEntries;
    Stats((ushort)e->key.trait, "e->key.trait < StatsByID.Size()", 0x185).adds++;
    if (m_nEntries > m_Params.max_entries)
        Drop(m_pFirst);
}

// Dromed.exe 0x004FC320
void cDonorCache::Drop(cDonorCacheEntry *e)
{
    Unlink(e);
    m_Table.RemoveByKey(&e->key);
    --m_nEntries;
    Stats((ushort)e->key.trait, "e->key.trait < StatsByID.Size()", 0x192).drops++;
    delete e;
}

// Dromed.exe 0x004FC480: to the newest end of the LRU list.
void cDonorCache::Touch(cDonorCacheEntry *e)
{
    Unlink(e);
    Append(e);
}

// Dromed.exe 0x004FC4F0
HRESULT cDonorCache::Init()
{
    sDonorCacheParams params;

    GetParams(&params);
    config_get_int("trait_cache_size", &params.max_entries);
    config_get_int("trait_cache_flags", &params.flags);
    SetParams(&params);
    return S_OK;
}

// Dromed.exe 0x004FC540
void DonorCacheCreate()
{
    IUnknown *outer = (IUnknown *)AppGetAggregated(&IID_IUnknown);

    new cDonorCache(outer);
    SafeRelease(outer);
}
