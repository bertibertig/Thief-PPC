// Thief PPC: src\object\propface.cpp: the generic bool, int, float, label
// and vector properties.
//
// PropertyInterfacesInit registers the five types' structure
// descriptions (one unnamed field each) with IStructDescTools; the
// property script service finds them by the properties' type names.

#include "propface.h"

#include "dataops_.h"
#include "propert_.h"
#include "sdestool.h"

// Dromed.exe 0x007E0CE0
static IPropertyManager *pPropMan;

// Dromed.exe 0x0040DD70
IPropertyManager *PropertyManager()
{
    if (pPropMan == NULL)
        pPropMan = AppGetObj(IPropertyManager);
    return pPropMan;
}

// The ops the generic properties give their stores (Dromed.exe 0x007E0CB0
// bool, 0x007E0CB8 int, 0x007E0CA0 label; float and vector alike).
static cSimpleDataOps gBoolOps;
static cSimpleDataOps gIntOps;
static cSimpleDataOps gFloatOps;
static cClassDataOps<Label> gLabelOps(kDataOpsZeroNew, "16b");
static cClassDataOps<mxs_vector> gVectorOps(kDataOpsZeroNew, "3l");

// Dromed.exe 0x004439A0
class cGenericBoolProperty : public cGenericProperty<IBoolProperty, &IID_IBoolProperty, int> {
public:
    cGenericBoolProperty(const sPropertyDesc *desc, IPropertyStore *store)
        : cGenericProperty<IBoolProperty, &IID_IBoolProperty, int>(desc, store)
    {
    }
    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "BOOL", sizeof(int) };
        return &desc;
    }
};

// Dromed.exe 0x00418B10
class cGenericIntProperty : public cGenericProperty<IIntProperty, &IID_IIntProperty, int> {
public:
    cGenericIntProperty(const sPropertyDesc *desc, IPropertyStore *store)
        : cGenericProperty<IIntProperty, &IID_IIntProperty, int>(desc, store)
    {
    }
    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "int", sizeof(int) };
        return &desc;
    }
};

// An int property with the caller's type description (Dromed.exe
// 0x004F21C0: a copy at +0xBC).
class cIntegralProperty : public cGenericIntProperty {
public:
    cIntegralProperty(const sPropertyDesc *desc, const sPropertyTypeDesc *type, IPropertyStore *store)
        : cGenericIntProperty(desc, store), m_Type(*type)
    {
    }
    virtual const sPropertyTypeDesc *DescribeType() { return &m_Type; }

private:
    sPropertyTypeDesc m_Type;
};

// Dromed.exe 0x004F22A0
class cGenericFloatProperty : public cGenericProperty<IFloatProperty, &IID_IFloatProperty, float> {
public:
    cGenericFloatProperty(const sPropertyDesc *desc, IPropertyStore *store)
        : cGenericProperty<IFloatProperty, &IID_IFloatProperty, float>(desc, store)
    {
    }
    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "float", sizeof(float) };
        return &desc;
    }
};

// Dromed.exe 0x00421090
class cGenericLabelProperty : public cGenericProperty<ILabelProperty, &IID_ILabelProperty, Label *> {
public:
    cGenericLabelProperty(const sPropertyDesc *desc, IPropertyStore *store)
        : cGenericProperty<ILabelProperty, &IID_ILabelProperty, Label *>(desc, store)
    {
    }
    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "Label", sizeof(Label) };
        return &desc;
    }
};

// Dromed.exe 0x004F2600
class cGenericVectorProperty : public cGenericProperty<IVectorProperty, &IID_IVectorProperty, mxs_vector *> {
public:
    cGenericVectorProperty(const sPropertyDesc *desc, IPropertyStore *store)
        : cGenericProperty<IVectorProperty, &IID_IVectorProperty, mxs_vector *>(desc, store)
    {
    }
    virtual const sPropertyTypeDesc *DescribeType()
    {
        static const sPropertyTypeDesc desc = { "Vector", sizeof(mxs_vector) };
        return &desc;
    }
};

// The property holds the only reference to its store once made; the ops
// go to the store the property ended up with (mixed for concrete ones).
template <class PROP>
static PROP *FinishProperty(PROP *prop, IPropertyStore *store, IDataOps *ops)
{
    SafeRelease(store);
    if (prop != NULL)
        prop->SetStoreOps(ops);
    return prop;
}

// Dromed.exe 0x004F1DA0
IBoolProperty *CreateBoolProperty(const sPropertyDesc *desc, ePropertyImpl impl)
{
    IPropertyStore *store = CreateGenericPropertyStore(impl, NULL);
    cGenericBoolProperty *prop = new cGenericBoolProperty(desc, store);

    return FinishProperty(prop, store, &gBoolOps);
}

// Dromed.exe 0x004F1F30
IIntProperty *CreateIntProperty(const sPropertyDesc *desc, ePropertyImpl impl)
{
    IPropertyStore *store = CreateGenericPropertyStore(impl, NULL);
    cGenericIntProperty *prop = new cGenericIntProperty(desc, store);

    return FinishProperty(prop, store, &gIntOps);
}

// Dromed.exe 0x004F2000: the caller keeps its reference to the store.
IIntProperty *CreateIntPropertyFromStore(const sPropertyDesc *desc, IPropertyStore *store)
{
    cGenericIntProperty *prop = new cGenericIntProperty(desc, store);

    return FinishProperty(prop, (IPropertyStore *)NULL, &gIntOps);
}

// Dromed.exe 0x004F20D0
IIntProperty *CreateIntegralProperty(const sPropertyDesc *desc, const sPropertyTypeDesc *type, ePropertyImpl impl)
{
    IPropertyStore *store = CreateGenericPropertyStore(impl, NULL);
    cIntegralProperty *prop = new cIntegralProperty(desc, type, store);

    return FinishProperty(prop, store, &gIntOps);
}

// Dromed.exe 0x004F21D0
IFloatProperty *CreateFloatProperty(const sPropertyDesc *desc, ePropertyImpl impl)
{
    IPropertyStore *store = CreateGenericPropertyStore(impl, NULL);
    cGenericFloatProperty *prop = new cGenericFloatProperty(desc, store);

    return FinishProperty(prop, store, &gFloatOps);
}

// Dromed.exe 0x004F2400
ILabelProperty *CreateLabelProperty(const sPropertyDesc *desc, ePropertyImpl impl)
{
    IPropertyStore *store = CreateGenericPropertyStore(impl, NULL);
    cGenericLabelProperty *prop = new cGenericLabelProperty(desc, store);

    return FinishProperty(prop, store, &gLabelOps);
}

// Dromed.exe 0x004F2530
IVectorProperty *CreateVectorProperty(const sPropertyDesc *desc, ePropertyImpl impl)
{
    IPropertyStore *store = CreateGenericPropertyStore(impl, NULL);
    cGenericVectorProperty *prop = new cGenericVectorProperty(desc, store);

    return FinishProperty(prop, store, &gVectorOps);
}

// Dromed.exe 0x004F2610
// Dromed.exe 0x006D41E8.. 0x006D43E8: the descriptions of BOOL, int,
// float, Label and Vector.
static sFieldDesc gBoolField = { "", kFieldTypeBool, sizeof(int), 0, kFieldFlagNone, 0, 0, 0, NULL };
static sStructDesc gBoolDesc = { "BOOL", sizeof(int), kStructFlagNone, 1, &gBoolField };
static sFieldDesc gIntField = { "", kFieldTypeInt, sizeof(int), 0, kFieldFlagNone, 0, 0, 0, NULL };
static sStructDesc gIntDesc = { "int", sizeof(int), kStructFlagNone, 1, &gIntField };
static sFieldDesc gFloatField = { "", kFieldTypeFloat, sizeof(float), 0, kFieldFlagNone, 0, 0, 0, NULL };
static sStructDesc gFloatDesc = { "float", sizeof(float), kStructFlagNone, 1, &gFloatField };
static sFieldDesc gLabelField = { "", kFieldTypeString, sizeof(Label), 0, kFieldFlagNone, 0, 0, 0, NULL };
static sStructDesc gLabelDesc = { "Label", sizeof(Label), kStructFlagNone, 1, &gLabelField };
static sFieldDesc gVectorField = { "", kFieldTypeVector, sizeof(mxs_vector), 0, kFieldFlagNone, 0, 0, 0, NULL };
static sStructDesc gVectorDesc = { "Vector", sizeof(mxs_vector), kStructFlagNone, 1, &gVectorField };

// Dromed.exe 0x004F2610 (objloop's application init)
void PropertyInterfacesInit()
{
    StructDescRegister(&gBoolDesc);
    StructDescRegister(&gIntDesc);
    StructDescRegister(&gFloatDesc);
    StructDescRegister(&gLabelDesc);
    StructDescRegister(&gVectorDesc);
}
