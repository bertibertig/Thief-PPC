// Thief PPC: src\object\relnull.cpp: the null relation, which the link
// manager returns for IDs and names it does not know and keeps in the
// slots of removed relations.

#include "relation.h"

#include "lnkquery.h"

class cNullRelation : public cUnknownRelation {
public:
    // Dromed.exe 0x004F09E0
    virtual const sRelationDesc *Describe()
    {
        static const sRelationDesc desc = { "NULL" };
        return &desc;
    }
    // Dromed.exe 0x004F09F0
    virtual RelationID GetID() { return RELID_NULL; }
    // Dromed.exe 0x004F0A00
    virtual const sRelationDataDesc *DescribeData()
    {
        static const sRelationDataDesc desc = LINK_NO_DATA;
        return &desc;
    }
    // Dromed.exe 0x004F0A10
    virtual IRelation *Inverse()
    {
        AddRef();
        return this;
    }
    // Dromed.exe 0x004F0A30
    virtual ILinkQuery *Query(ObjID, ObjID) { return CreateEmptyLinkQuery(); }
    // Dromed.exe 0x004F0A60
    virtual HRESULT Listen(ulong, RelationListenFunc, void *) { return E_FAIL; }

    // Folded slots returning 0 / E_FAIL in 1.37.
    virtual HRESULT SetID(RelationID) { return E_FAIL; }
    virtual LinkID Add(ObjID, ObjID) { return LINKID_NULL; }
    virtual LinkID AddFull(ObjID, ObjID, void *) { return LINKID_NULL; }
    virtual HRESULT Remove(LinkID) { return E_FAIL; }
    virtual int Get(LinkID, sLink *) { return FALSE; }
    virtual HRESULT SetData(LinkID, void *) { return E_FAIL; }
    virtual void *GetData(LinkID) { return NULL; }
    virtual HRESULT Notify(eRelationNotifyMsg, RelationNotifyData) { return S_OK; }
    virtual LinkID GetSingleLink(ObjID, ObjID) { return LINKID_NULL; }
    virtual int AnyLinks(ObjID, ObjID) { return FALSE; }
};

IRelation *CreateNullRelation()
{
    return new cNullRelation;
}
