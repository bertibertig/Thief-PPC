// Thief PPC: src\object\propman.h: the property manager, the aggregate
// member that owns every property (vtable 0x00687C20 in Dromed.exe).
#ifndef PROPMAN_H
#define PROPMAN_H

#include "property.h"

DECLARE_LG_GUID(IID_IPropertyManager);

struct sPropertyIter {
    PropertyID id;
};

// Vtable slots 0x0C..0x24.
struct IPropertyManager : public IUnknown {
    virtual IProperty *GetProperty(PropertyID id) = 0;
    virtual IProperty *GetPropertyNamed(const char *name) = 0;
    virtual HRESULT Notify(ePropertyNotifyMsg msg, PropNotifyData data) = 0;
    virtual HRESULT BeginIter(sPropertyIter *iter) = 0;
    virtual IProperty *NextIter(sPropertyIter *iter) = 0;
    virtual int AddProperty(IProperty *prop, PropertyID *id) = 0;
    virtual int DelProperty(IProperty *prop) = 0;
};

#endif
