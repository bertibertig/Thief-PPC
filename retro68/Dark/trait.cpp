// Thief PPC: src\object\trait.cpp: the inherited and cached traits.
//
// The cached search (cCachedTraitQuery) walks the donors depth first like
// cClosureQuery, with a stack frame per open object: the object, whether
// it has the trait itself, the query of its direct donors (in priority
// order), and the donor found below it and the direct donor it came
// through. A finished frame stores its result in the donor cache; a cache
// hit yields the cached donor at once and goes on only below the direct
// donor it came through. In 1.37 the children of a frame come from a
// kTraitQueryDonors query (later engines walk the MetaProp link set).

#include "trait_.h"

#include "appagg.h"
#include "config.h"
#include "thief_platform.h"
#include "traisrch.h"
#include "traitman.h"

// Dromed.exe 0x004F8CC0
HRESULT cBaseTrait::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_ITrait) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x004F8D30
ULONG cBaseTrait::Release()
{
    if (--m_nRefs != 0)
        return m_nRefs;
    delete this;
    return 0;
}

// Dromed.exe 0x004F8D60
IObjectQuery *cUninheritedTrait::GetAllDonors(ObjID obj)
{
    if (IntrinsicTo(obj))
        return CreateSingleObjectQuery(obj);
    return CreateEmptyObjectQuery();
}

// The objects of inner that have trait intrinsically.
class cTraitFilterQuery : public cFilterObjectQuery {
public:
    cTraitFilterQuery(IObjectQuery *inner, ITrait *trait) : cFilterObjectQuery(inner), m_pTrait(trait)
    {
        m_pTrait->AddRef();
        Skip();
    }
    // Dromed.exe 0x004F8F90
    virtual ~cTraitFilterQuery() { SafeRelease(m_pTrait); }

protected:
    // Dromed.exe 0x004F8F70
    virtual int Filter(ObjID obj) { return m_pTrait->IntrinsicTo(obj); }

private:
    ITrait *m_pTrait; // +0x0C
};

// The reference stays (1.37 never runs the destructor).
cInheritedTrait::cInheritedTrait(const sTraitDesc &desc, const sTraitPredicate &pred)
    : cPredicateTrait(desc, pred), m_pTraitMan(AppGetObj(ITraitManager))
{
}

// Dromed.exe 0x004F8D90
int cInheritedTrait::PossessedBy(ObjID obj)
{
    if (IntrinsicTo(obj))
        return TRUE;
    return GetDonor(obj) != OBJ_NULL;
}

// The first donor that is not obj itself.
static ObjID FirstDonor(IObjectQuery *query, ObjID obj)
{
    ObjID result = OBJ_NULL;

    if (!query->Done())
        result = query->Object();
    if (result == obj) {
        query->Next();
        result = query->Done() ? OBJ_NULL : query->Object();
    }
    query->Release();
    return result;
}

// Dromed.exe 0x004F8DD0
ObjID cInheritedTrait::GetDonor(ObjID obj)
{
    return FirstDonor(GetAllDonors(obj), obj);
}

// Dromed.exe 0x004F8E30: obj and its donors, nearest first, that have the
// trait themselves.
IObjectQuery *cInheritedTrait::GetAllDonors(ObjID obj)
{
    IObjectQuery *inner = m_pTraitMan->Query(obj, kTraitQueryAllDonors);
    IObjectQuery *outer = new cTraitFilterQuery(inner, this);

    inner->Release();
    return outer;
}

// Dromed.exe 0x004F9000
IObjectQuery *cInheritedTrait::GetAllHeirs(ObjID obj, eObjConcreteness which)
{
    IObjectQuery *inner = m_pTraitMan->Query(obj, kTraitQueryAllDescendents);
    IObjectQuery *outer = new cConcretenessFilterQuery(inner, which);

    inner->Release();
    return outer;
}

struct sStackFrame {
    ObjID node;
    int intrinsic;
    IObjectQuery *children; // the direct donors still to search
    ObjID donor;            // the donor found so far
    ObjID through;          // the direct donor it came through
};

class cCachedTraitQuery : public cBaseObjectQuery {
public:
    cCachedTraitQuery(ObjID obj, ITrait *trait, TraitID id);
    virtual ~cCachedTraitQuery();

    // Dromed.exe 0x004F9BE0
    virtual int Done() { return Top().node == OBJ_NULL; }
    // Dromed.exe 0x004F9C00
    virtual ObjID Object() { return m_YieldMe != OBJ_NULL ? m_YieldMe : Top().node; }
    virtual HRESULT Next();

private:
    struct sNode {
        sNode *next;
        sStackFrame frame;
    };

    sStackFrame &Top() { return m_pTop->frame; }
    // Dromed.exe 0x004F9E50 (cSimpleDList<sStackFrame>::Prepend)
    void Push(const sStackFrame &frame)
    {
        sNode *node = new sNode;

        node->next = m_pTop;
        node->frame = frame;
        m_pTop = node;
    }
    // Dromed.exe 0x004F9DE0 (cSimpleStack<sStackFrame>::Pop)
    sStackFrame Pop()
    {
        sNode *node = m_pTop;
        sStackFrame frame = node->frame;

        m_pTop = node->next;
        delete node;
        return frame;
    }
    int Expand(sStackFrame *frame);
    void Open(ObjID obj);
    void PropagateDonor(const sStackFrame &finished);
    int Contract();
    void NextObj();
    void Skip();

    TraitID m_ID;        // +0x08
    ITrait *m_pTrait;    // +0x0C
    sNode *m_pTop;       // +0x10, a frame with node 0 at the bottom
    int m_bSpew;         // +0x18
    ObjID m_YieldMe;     // +0x1C, a cached donor to give next
    ObjID m_SkipMe;      // +0x20, the cached donor, not to be given again

    static IDonorCache *gm_pCache;
    static ITraitManager *gm_pTraitMan;
};

IDonorCache *cCachedTraitQuery::gm_pCache;
ITraitManager *cCachedTraitQuery::gm_pTraitMan;

// Inlined in cCachedTrait::GetAllDonors 0x004F9410. The interfaces are
// fetched once and kept.
cCachedTraitQuery::cCachedTraitQuery(ObjID obj, ITrait *trait, TraitID id)
    : m_ID(id), m_pTrait(trait), m_pTop(NULL), m_bSpew(FALSE), m_YieldMe(OBJ_NULL), m_SkipMe(OBJ_NULL)
{
    sStackFrame bottom = { OBJ_NULL, FALSE, NULL, OBJ_NULL, OBJ_NULL };

    Push(bottom);
    m_bSpew = config_is_defined("trait_cache_spew");
    if (m_bSpew)
        ThiefLog("Start %s search on %d\n", m_pTrait->Describe()->name, obj);
    m_pTrait->AddRef();
    if (gm_pCache == NULL)
        gm_pCache = AppGetObj(IDonorCache);
    if (gm_pTraitMan == NULL)
        gm_pTraitMan = AppGetObj(ITraitManager);
    Open(obj);
    Skip();
}

// Dromed.exe 0x004F9C20: the open frames that know their donor go into
// the cache.
cCachedTraitQuery::~cCachedTraitQuery()
{
    sStackFrame frame;

    while (Top().node != OBJ_NULL) {
        frame = Pop();
        SafeRelease(frame.children);
        if (m_bSpew)
            ThiefLog("Unwinding %d.  ", frame.node);
        if (frame.donor != OBJ_NULL) {
            if (m_bSpew)
                ThiefLog("Caching donor %d through %d", frame.donor, frame.through);
            gm_pCache->SetDonor(frame.node, m_ID, frame.donor, frame.through);
        }
        PropagateDonor(frame);
        if (m_bSpew)
            ThiefLog("\n");
    }
    if (m_bSpew)
        ThiefLog("End search.\n");
    while (m_pTop != NULL)
        Pop();
    SafeRelease(m_pTrait);
}

// Dromed.exe 0x004F9620: the children of frame; FALSE if there are none
// to search.
int cCachedTraitQuery::Expand(sStackFrame *frame)
{
    ObjID obj = frame->node, donor, through;
    IObjectQuery *rest;

    if (obj == m_SkipMe) {
        m_SkipMe = OBJ_NULL;
        if (m_bSpew)
            ThiefLog("Expanding past %d\n", obj);
    }
    m_YieldMe = OBJ_NULL;
    if (gm_pCache->GetDonor(obj, m_ID, &donor, &through)) {
        if (m_bSpew)
            ThiefLog("Cache: %d has %d through %d\n", obj, donor, through);
        if (donor == OBJ_NULL) {
            frame->children = CreateEmptyObjectQuery();
            return FALSE;
        }
        frame->donor = donor;
        frame->through = through;
        if (donor != m_SkipMe) {
            m_YieldMe = donor;
            m_SkipMe = donor;
        }
        // On past the donors before the one the cached donor came through.
        rest = gm_pTraitMan->Query(obj, kTraitQueryDonors);
        for (; !rest->Done(); rest->Next()) {
            if (rest->Object() == through)
                break;
        }
        frame->children = rest;
        // Port: a stale entry whose direct donor is gone ends the frame
        // (1.37 would open the object of a finished query).
        return !rest->Done();
    }
    frame->children = gm_pTraitMan->Query(obj, kTraitQueryDonors);
    return !frame->children->Done();
}

// Dromed.exe 0x004F9730
void cCachedTraitQuery::Open(ObjID obj)
{
    sStackFrame frame = { obj, FALSE, NULL, OBJ_NULL, OBJ_NULL };

    frame.intrinsic = m_pTrait->IntrinsicTo(obj);
    if (m_bSpew)
        ThiefLog("Opening %d intrinsic %d\n", obj, frame.intrinsic);
    Push(frame);
}

// Dromed.exe 0x004F9BB0: the parent takes the finished child's donor
// unless it has one.
void cCachedTraitQuery::PropagateDonor(const sStackFrame &finished)
{
    if (Top().donor == OBJ_NULL) {
        Top().donor = finished.intrinsic ? finished.node : finished.donor;
        Top().through = finished.node;
    }
}

// Dromed.exe 0x004F97E0: close the finished frames (into the cache) up
// to the next one with children left; FALSE at the bottom.
int cCachedTraitQuery::Contract()
{
    sStackFrame finished;

    if (Top().node == OBJ_NULL)
        return FALSE;
    while (Top().children->Done()) {
        finished = Pop();
        SafeRelease(finished.children);
        if (m_bSpew)
            ThiefLog("Closing %d  Donor: %d through %d Intrinsic: %d\n", finished.node, finished.donor,
                     finished.through, finished.intrinsic);
        gm_pCache->SetDonor(finished.node, m_ID, finished.donor, finished.through);
        if (Top().node == OBJ_NULL)
            return FALSE;
        PropagateDonor(finished);
        Top().children->Next();
    }
    return TRUE;
}

void cCachedTraitQuery::NextObj()
{
    if (!Expand(&Top()) && !Contract())
        return;
    Open(Top().children->Object());
}

// On to an object to give: a cached donor, or an object with the trait
// that is not the cached donor again.
void cCachedTraitQuery::Skip()
{
    while (!Done() && m_YieldMe == OBJ_NULL && !(Top().intrinsic && Top().node != m_SkipMe)) {
        if (m_bSpew)
            ThiefLog("Skipping %d\n", Top().node);
        NextObj();
    }
}

// Dromed.exe 0x004F9910
HRESULT cCachedTraitQuery::Next()
{
    NextObj();
    Skip();
    return S_OK;
}

// Dromed.exe 0x004F9100: the references stay (1.37 never runs the
// destructor, 0x004F9210).
cCachedTrait::cCachedTrait(const sTraitDesc &desc, const sTraitPredicate &pred)
    : cInheritedTrait(desc, pred), m_pCache(AppGetObj(IDonorCache))
{
    m_ID = m_pCache->NewTrait(&m_Desc);
}

// Dromed.exe 0x004F9250: the first level of the search through the
// cache. TRUE: *donor is the donor; FALSE: *donor is the first direct
// donor to search from.
int cCachedTrait::get_cached_donor(ObjID obj, ObjID *donor)
{
    IObjectQuery *query = m_pTraitMan->Query(obj, kTraitQueryDonors);
    ObjID qobj, cached, through;

    for (; !query->Done(); query->Next()) {
        qobj = query->Object();
        if (IntrinsicTo(qobj)) {
            m_pCache->SetDonor(obj, m_ID, qobj, qobj);
            *donor = qobj;
            query->Release();
            return TRUE;
        }
        if (m_pCache->GetDonor(qobj, m_ID, &cached, &through)) {
            if (cached == OBJ_NULL)
                continue;
            *donor = cached;
            m_pCache->SetDonor(obj, m_ID, cached, qobj);
            query->Release();
            return TRUE;
        }
        *donor = qobj;
        query->Release();
        return FALSE;
    }
    *donor = OBJ_NULL;
    m_pCache->SetDonor(obj, m_ID, OBJ_NULL, OBJ_NULL);
    query->Release();
    return TRUE;
}

// Dromed.exe 0x004F9370
ObjID cCachedTrait::GetDonor(ObjID obj)
{
    ObjID donor, through;

    if (m_pCache->GetDonor(obj, m_ID, &donor, &through))
        return donor;
    if (get_cached_donor(obj, &donor))
        return donor;
    return FirstDonor(GetAllDonors(obj), obj);
}

// Dromed.exe 0x004F9410
IObjectQuery *cCachedTrait::GetAllDonors(ObjID obj)
{
    return new cCachedTraitQuery(obj, this, m_ID);
}

// Dromed.exe 0x004F9D80: the heirs of obj forget their donors (obj
// itself is not flushed: the query starts below it).
HRESULT cCachedTrait::Touch(ObjID obj)
{
    IObjectQuery *objs;

    if (obj == OBJ_NULL)
        return m_pCache->Flush(FLUSH_ALL_OBJS, m_ID);
    objs = m_pTraitMan->Query(obj, kTraitQueryAllDescendents);
    m_pCache->FlushObjSet(objs, m_ID);
    objs->Release();
    return S_OK;
}
