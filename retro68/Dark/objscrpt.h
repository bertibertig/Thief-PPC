// Thief PPC: src\script\objscrpt.h: the object script service
// (IObjectScriptService, "Object" in the script modules): create, destroy,
// name, find and place objects and their metaproperties.
//
// Slot order of 1.37's cObjectSrv vtable (0x006852D0): Init 0x0C, End
// 0x10, BeginCreate 0x14, EndCreate, Create, Destroy, Exists 0x24,
// SetName, GetName 0x2C, Named 0x30, AddMetaProperty 0x34,
// RemoveMetaProperty, HasMetaProperty, InheritsFrom 0x40, IsTransient
// 0x44, SetTransience, Position 0x4C, Facing, Teleport 0x54,
// AddMetaPropertyToMany 0x58, RemoveMetaPropertyFromMany,
// RenderedThisFrame 0x60. LG's IID 0xDF (0x006852B0).
#ifndef OBJSCRPT_H
#define OBJSCRPT_H

#include "objscrt.h"
#include "scrptsrv.h"
#include "scrpttyp.h"

DECLARE_LG_GUID(IID_IObjectScriptService);

struct IObjectScriptService : public IAutoScriptService {
    virtual object BeginCreate(object archetype) = 0;
    virtual HRESULT EndCreate(object obj) = 0;
    virtual object Create(object archetype) = 0;
    virtual HRESULT Destroy(object obj) = 0;
    virtual true_bool Exists(object obj) = 0;
    virtual HRESULT SetName(object obj, const char *name) = 0;
    virtual cScrStr GetName(object obj) = 0;
    virtual object Named(const char *name) = 0;
    virtual HRESULT AddMetaProperty(object obj, object metaProp) = 0;
    virtual HRESULT RemoveMetaProperty(object obj, object metaProp) = 0;
    virtual true_bool HasMetaProperty(object obj, object metaProp) = 0;
    virtual true_bool InheritsFrom(object obj, object archetype) = 0;
    virtual true_bool IsTransient(object obj) = 0;
    virtual HRESULT SetTransience(object obj, true_bool transient) = 0;
    virtual cScrVec Position(object obj) = 0;
    virtual cScrVec Facing(object obj) = 0;
    virtual HRESULT Teleport(object obj, const cScrVec &position, const cScrVec &facing, object refFrame) = 0;
    virtual int AddMetaPropertyToMany(object metaProp, const cScrStr &toSet) = 0;
    virtual int RemoveMetaPropertyFromMany(object metaProp, const cScrStr &toSet) = 0;
    virtual true_bool RenderedThisFrame(object obj) = 0;
};

#endif
