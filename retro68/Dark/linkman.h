// Thief PPC: src\object\linkman.h: the link manager, the aggregate member
// that owns every relation (vtable 0x00686930 in Dromed.exe). The link
// system is critical-path step 1.6, which checks the parameters of the
// slots after Notify (0x14); the object system calls only Notify.
#ifndef LINKMAN_H
#define LINKMAN_H

#include "comtools.h"
#include "objtype.h"

DECLARE_LG_GUID(IID_ILinkManager);

typedef long LinkID;
typedef short RelationID;
typedef ulong eRelationNotifyMsg;
typedef void *RelationNotifyData;
struct IRelation;
struct ILinkQuery;
struct IRelationQueryDatabase;
struct sLink;
struct sRelationIter;

// Vtable slots 0x0C..0x74.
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
    virtual HRESULT AddRelation(IRelation *relation) = 0;
    virtual HRESULT RemoveRelation(RelationID id) = 0;
    virtual HRESULT ReplaceRelation(RelationID id, IRelation *relation) = 0;
    virtual HRESULT AddQueryDB(IRelationQueryDatabase *db, ulong kinds) = 0;
    virtual HRESULT RemoveQueryDB(IRelationQueryDatabase *db, ulong kinds) = 0;
    virtual HRESULT Lock() = 0;
    virtual HRESULT Unlock() = 0;
    virtual long GetLockCount() = 0;
    virtual int LinkValid(LinkID id, int birth) = 0;
    virtual int LinkBirth(LinkID id) = 0;
    virtual int LinkDeath(LinkID id) = 0;
};

#endif
