// Thief PPC: src\object\propface.h, strprop.h and nameprop.h: the typed
// property interfaces of the engine (slots 0x48..0x58: Set, TouchValue,
// Get, GetSimple, IterNextValue) and the functions that make the generic
// ones. Get falls back to the donor (archetype or metaproperty) when the
// object has no value of its own; GetSimple does not.
#ifndef PROPFACE_H
#define PROPFACE_H

#include "property.h"
#include "matrixs.h"

DECLARE_LG_GUID(IID_IBoolProperty);
DECLARE_LG_GUID(IID_IIntProperty);
DECLARE_LG_GUID(IID_IFloatProperty);
DECLARE_LG_GUID(IID_ILabelProperty);
DECLARE_LG_GUID(IID_IVectorProperty);
DECLARE_LG_GUID(IID_IStringProperty);
DECLARE_LG_GUID(IID_IInvStringProperty);

struct IPropertyStore;

// 16 characters, not always terminated.
struct Label {
    char text[16];
};

#define DECLARE_TYPED_PROPERTY(IFACE, TYPE)                                                       \
    struct IFACE : public IProperty {                                                             \
        virtual HRESULT Set(ObjID obj, TYPE value) = 0;                                           \
        virtual int TouchValue(ObjID obj, TYPE value) = 0;                                        \
        virtual int Get(ObjID obj, TYPE *value) = 0;                                              \
        virtual int GetSimple(ObjID obj, TYPE *value) = 0;                                        \
        virtual int IterNextValue(sPropertyObjIter *iter, ObjID *next, TYPE *value) = 0;          \
    }

DECLARE_TYPED_PROPERTY(IBoolProperty, int);
DECLARE_TYPED_PROPERTY(IIntProperty, int);
DECLARE_TYPED_PROPERTY(IFloatProperty, float);
DECLARE_TYPED_PROPERTY(ILabelProperty, Label *);
DECLARE_TYPED_PROPERTY(IVectorProperty, mxs_vector *);
DECLARE_TYPED_PROPERTY(IStringProperty, const char *);

// A string property that also finds the object by its value (slot 0x5C).
struct IInvStringProperty : public IStringProperty {
    virtual int GetObj(const char *value, ObjID *obj) = 0;
};

// propface.cpp
IBoolProperty *CreateBoolProperty(const sPropertyDesc *desc, ePropertyImpl impl);              // 0x004F1DA0
IIntProperty *CreateIntProperty(const sPropertyDesc *desc, ePropertyImpl impl);                // 0x004F1F30
IIntProperty *CreateIntPropertyFromStore(const sPropertyDesc *desc, IPropertyStore *store);    // 0x004F2000
IIntProperty *CreateIntegralProperty(const sPropertyDesc *desc, const sPropertyTypeDesc *type,
                                     ePropertyImpl impl);                                       // 0x004F20D0
IFloatProperty *CreateFloatProperty(const sPropertyDesc *desc, ePropertyImpl impl);            // 0x004F21D0
ILabelProperty *CreateLabelProperty(const sPropertyDesc *desc, ePropertyImpl impl);            // 0x004F2400
IVectorProperty *CreateVectorProperty(const sPropertyDesc *desc, ePropertyImpl impl);          // 0x004F2530
void PropertyInterfacesInit();                                                                  // 0x004F2610
// strprop.cpp, nameprop.cpp
IStringProperty *CreateStringProperty(const sPropertyDesc *desc, ePropertyImpl impl);          // 0x004F7480
IInvStringProperty *CreateInvStringProperty(const sPropertyDesc *desc, ePropertyImpl impl);    // 0x004F7910

#endif
