// Thief PPC: src\object\traitq.cpp: the trait manager's queries. Direct
// donors come from obj's MetaProp links (highest priority first), the
// archetype is the link with priority 0, descendents are the inverse
// links; the transitive types search depth first over those.

#include "traitma_.h"

#include "donorq.h"
#include "lnkquery.h"
#include "traisrch.h"
#include "traitlnk.h"

// The transitive closure of a query type.
class cClosureQuery : public cDepthFirstObjectQuery {
public:
    cClosureQuery(ObjID obj, eTraitQueryType type, ITraitManager *traitMan)
        : cDepthFirstObjectQuery(obj), m_Type(type), m_pTraitMan(traitMan)
    {
        traitMan->AddRef();
    }
    // Dromed.exe 0x004FA100
    virtual ~cClosureQuery() { SafeRelease(m_pTraitMan); }

protected:
    // Dromed.exe 0x004FA0E0
    virtual IObjectQuery *Successors(ObjID obj) { return m_pTraitMan->Query(obj, m_Type); }

private:
    eTraitQueryType m_Type;         // +0x14
    ITraitManager *m_pTraitMan;     // +0x18
};

// Dromed.exe 0x004F9ED0: the transitive archetype and descendent queries
// start below obj, the transitive donor query with obj itself.
IObjectQuery *cTraitManager::Query(ObjID obj, eTraitQueryType type)
{
    IObjectQuery *query;
    ILinkQuery *links;
    IRelation *inverse;

    if (type & kTraitQueryTransitive) {
        type &= ~kTraitQueryTransitive;
        query = new cClosureQuery(obj, type, this);
        if (type == kTraitQueryArchetype || type == kTraitQueryDescendents)
            query->Next();
        return query;
    }
    switch (type) {
    case kTraitQueryDonors:
        if (GetObjectMetaPropLinks(obj) == NULL)
            break;
        links = m_pMetaProps->Query(obj, LINKOBJ_WILDCARD);
        query = new cPriLinkDonorQuery(links);
        SafeRelease(links);
        return query;
    case kTraitQueryArchetype:
        return new cSingleDonorQuery(GetArchetype(obj));
    case kTraitQueryDescendents:
        inverse = m_pMetaProps->Inverse();
        links = inverse->Query(obj, LINKOBJ_WILDCARD);
        query = new cPriLinkDonorQuery(links);
        SafeRelease(inverse);
        SafeRelease(links);
        return query;
    }
    return CreateEmptyObjectQuery();
}
