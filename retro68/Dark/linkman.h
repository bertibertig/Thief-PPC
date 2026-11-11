// Thief PPC: src\object\linkman.h and linkint.h: the link manager, the
// aggregate member that owns every relation (vtable 0x00686930 in
// Dromed.exe), and the internal interface the relations, stores and
// queries reach it through (cLinkManagerKnower::linkMan).
#ifndef LINKMAN_H
#define LINKMAN_H

#include "linkbase.h"

DECLARE_LG_GUID(IID_ILinkManager);
DECLARE_LG_GUID(IID_ILinkManagerInternal);

struct IRelation;
struct ILinkQuery;

// Vtable slots 0x0C..0x68.
struct ILinkManager : public IUnknown {
    virtual IRelation *GetRelation(RelationID id) = 0;
    virtual IRelation *GetRelationNamed(const char *name) = 0;
    virtual HRESULT Notify(eRelationNotifyMsg msg, RelationNotifyData data) = 0;
    virtual HRESULT IterStart(sRelationIter *iter) = 0;
    virtual int IterNext(sRelationIter *iter, RelationID *id) = 0;
    virtual HRESULT IterStop(sRelationIter *iter) = 0;
    virtual LinkID Add(ObjID source, ObjID dest, RelationID id) = 0;
    virtual LinkID AddFull(ObjID source, ObjID dest, RelationID id, void *data) = 0;
    virtual HRESULT Remove(LinkID id) = 0;
    virtual int Get(LinkID id, sLink *out) = 0;
    virtual HRESULT SetData(LinkID id, void *data) = 0;
    virtual void *GetData(LinkID id) = 0;
    virtual ILinkQuery *Query(ObjID source, ObjID dest, RelationID id) = 0;
    virtual LinkID RemapOnLoad(LinkID id) = 0;
    virtual LinkID GetSingleLink(RelationID id, ObjID source, ObjID dest) = 0;
    virtual int AnyLinks(RelationID id, ObjID source, ObjID dest) = 0;
    virtual RelationID AddRelation(IRelation *relation) = 0;
    virtual HRESULT RemoveRelation(RelationID id) = 0;
    virtual HRESULT ReplaceRelation(RelationID id, IRelation *relation) = 0;
    virtual HRESULT AddQueryDB(ILinkQueryDatabase *db, ulong cases) = 0;
    virtual HRESULT RemoveQueryDB(ILinkQueryDatabase *db, ulong cases) = 0;
    // Queries made under a lock skip the links born after it, and links
    // removed under a lock die when the last lock goes.
    virtual int Lock() = 0;
    virtual HRESULT Unlock(int lock) = 0;
    virtual long GetLockCount() = 0;
};

// Slots 0x6C..0x74.
struct ILinkManagerInternal : public ILinkManager {
    virtual int LinkValid(LinkID id, int lock) = 0;
    virtual HRESULT LinkBirth(LinkID id) = 0;
    // TRUE: the link dies when the last lock goes.
    virtual int LinkDeath(LinkID id) = 0;
};

// Dromed.exe 0x007DCC4C (cLinkManagerKnower::linkMan): set by the link
// manager's Init, cleared by its End.
extern ILinkManagerInternal *g_pLinkMan;

HRESULT LinkManagerCreate();

#endif
