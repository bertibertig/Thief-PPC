// Thief PPC: src\object\traitlnk.cpp.

#include "traitlnk.h"

#include "linkdb.h"
#include "linkman.h"
#include "lnkbyobj.h"
#include "relation.h"
#include "traitman.h"

#include <string.h>

RelationID gMetaPropRelID;

// The links by source in falling priority (the link data).
class PrioritizedLinksByObj : public LinksByObj {
protected:
    // Dromed.exe 0x004FA3B0
    virtual int CompareLinks(LinkID a, LinkID b)
    {
        return *(tMetaPropertyPriority *)g_pLinkMan->GetData(b) - *(tMetaPropertyPriority *)g_pLinkMan->GetData(a);
    }
};

// Dromed.exe 0x007E0D0C
static PrioritizedLinksByObj *MetaPropTable;

// Dromed.exe 0x004FA230
cLinkSet *GetObjectMetaPropLinks(ObjID obj)
{
    cLinkSet *links = NULL;

    if (MetaPropTable == NULL)
        CriticalMsg("MetaPropTable != NULL", "r:\\prj\\campatch\\skup\\campatch\\src\\traitlnk.cpp", 0x70);
    MetaPropTable->Lookup(obj, &links);
    return links;
}

// Dromed.exe 0x004FA2C0 (static): the source database is the prioritized
// table, the destination database a private one.
static RelationID CreateMetaPropRelation()
{
    static const sRelationDesc desc = { LINK_METAPROP_NAME, kRelationNoEdit, 0, 0 };
    static const sRelationDataDesc ddesc = { "tMetaPropertyPriority", sizeof(tMetaPropertyPriority),
                                             kRelationDataAutoCreate, NULL, "l" };
    sCustomRelationDesc custom;
    IRelation *relation;
    RelationID id;

    memset(&custom, 0, sizeof(custom));
    MetaPropTable = new PrioritizedLinksByObj;
    custom.DBs[kRelationSourceKnown] = new cFromObjQueryDatabase(MetaPropTable, TRUE);
    custom.DBs[kRelationDestKnown] = CreateKnownDestLinkQueryDatabase();
    relation = CreateCustomRelation(&desc, &ddesc, &custom);
    id = relation->GetID();
    if (id == RELID_NULL)
        CriticalMsg("retval != RELID_NULL", "r:\\prj\\campatch\\skup\\campatch\\src\\traitlnk.cpp", 0x65);
    relation->Release();
    SafeRelease(custom.DBs[kRelationSourceKnown]);
    // Port: 1.37 keeps this reference.
    SafeRelease(custom.DBs[kRelationDestKnown]);
    return id;
}

// Dromed.exe 0x004FA290. 1.37 first registers the structure description
// of the priority with IStructDescTools (the editor's view of the data),
// which the port does not have yet.
void InitTraitRelations()
{
    gMetaPropRelID = CreateMetaPropRelation();
}
