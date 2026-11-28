// Thief PPC: src\script\propscpt.h: the property script service
// (IPropertyScriptService, "Property" in the script modules): read and
// write an object's property (or one field of it) by the property's name,
// add, remove, copy, test.
//
// Slot order of 1.37's cPropertySrv vtable (0x006853C0): Init 0x0C, End
// 0x10, Get 0x14, Set (with field) 0x18, Set (whole value) 0x1C, Add
// 0x20, Remove 0x24, CopyFrom 0x28, Possessed 0x2C. LG's IID 0xDA
// (0x006853B0).
#ifndef PROPSCPT_H
#define PROPSCPT_H

#include "objscrt.h"
#include "scrptsrv.h"
#include "scrpttyp.h"

DECLARE_LG_GUID(IID_IPropertyScriptService);

struct IPropertyScriptService : public IAutoScriptService {
    // pszField NULL: the whole value (a property of one field).
    virtual cMultiParm Get(object obj, const char *pszProp, const char *pszField) = 0;
    virtual HRESULT Set(object obj, const char *pszProp, const char *pszField, const cMultiParm &value) = 0;
    virtual HRESULT Set(object obj, const char *pszProp, const cMultiParm &value) = 0;
    virtual HRESULT Add(object obj, const char *pszProp) = 0;
    virtual HRESULT Remove(object obj, const char *pszProp) = 0;
    virtual HRESULT CopyFrom(object targ, const char *pszProp, object src) = 0;
    virtual BOOL Possessed(object obj, const char *pszProp) = 0;
};

#endif
