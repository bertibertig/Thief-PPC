// Thief PPC: x:\prj\tech\h\aggmemb.h: the interfaces of a COM aggregate
// and of its members (comtools\genagg.cpp is the implementation).
//
// A member adds its interface (pAggregated) under an ID and, optionally, a
// control object (pControl, IAggregateMemberControl) with a priority and
// ordering constraints. IAggregate::Init sorts the controls by priority
// (lowest first), applies the constraints, then calls Connect, PostConnect
// and Init on each; End calls End and Disconnect in reverse order.
#ifndef AGGMEMB_H
#define AGGMEMB_H

#include "comtools.h"

DECLARE_LG_GUID(IID_IAggregate);
DECLARE_LG_GUID(IID_IAggregateMemberControl);

// Constraint kinds: this member before or after the one named.
enum eConstraintKind {
    kNullConstraint = 0,
    kConstrainBefore = 1,
    kConstrainAfter = 2
};

// A list of these ends with kind 0.
struct sRelativeConstraint {
    int kind;
    const GUID *pID;
};

// pFirst must be initialized before pSecond.
struct sAbsoluteConstraint {
    const GUID *pFirst;
    const GUID *pSecond;
};

// 0x18 bytes in the original.
struct sAggAddInfo {
    const GUID *pID;
    const char *pszName;
    IUnknown *pAggregated;
    IUnknown *pControl;
    int controlPriority;
    const sRelativeConstraint *pControlConstraints;
};

// Vtable slots 0x0C..0x1C.
struct IAggregateMemberControl : public IUnknown {
    virtual HRESULT Connect() = 0;
    virtual HRESULT PostConnect() = 0;
    virtual HRESULT Init() = 0;
    virtual HRESULT End() = 0;
    virtual HRESULT Disconnect() = 0;
};

// Vtable slots 0x0C..0x24 (0x24 is the destructor).
struct IAggregate : public IUnknown {
    virtual HRESULT Add(const sAggAddInfo *infos, uint count) = 0;
    virtual HRESULT Init() = 0;
    virtual HRESULT End() = 0;
    virtual int ReleaseAll() = 0;
    virtual void BeginSelfReference() = 0;
    virtual void EndSelfReference() = 0;
    virtual ~IAggregate() {}
};

// genagg.cpp: a new aggregate (fUseTable: an interface table; always
// TRUE in the engine).
IAggregate *CreateGenericAggregate(const char *name, int fUseTable);
// Add one member to the aggregate outer is part of.
void AddToAggregate(IUnknown *outer, const sAggAddInfo *infos, uint count);

// A control object that forwards to plain functions of a C-style member
// (pObject is passed to each; NULL functions succeed).
typedef HRESULT (*tAggControlFn)(void *pObject);
IUnknown *CreateComplexAggregateControl(void *pObject, tAggControlFn pfnRelease, tAggControlFn pfnConnect,
                                        tAggControlFn pfnPostConnect, tAggControlFn pfnInit,
                                        tAggControlFn pfnEnd, tAggControlFn pfnDisconnect);

#endif
