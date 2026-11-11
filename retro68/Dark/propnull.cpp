// Thief PPC: src\object\propnull.cpp: the null property.

#include "propnull.h"

// Dromed.exe 0x004F6DE0
HRESULT cNullProperty::QueryInterface(REFIID id, void **ppObject)
{
    if (IsEqualGUID(id, &IID_IProperty) || IsEqualGUID(id, &IID_IUnknown)) {
        *ppObject = this;
        AddRef();
        return S_OK;
    }
    *ppObject = NULL;
    return E_NOINTERFACE;
}

// Dromed.exe 0x004F6E40 (0x006D4530)
const sPropertyDesc *cNullProperty::Describe()
{
    static const sPropertyDesc desc = { "NULL" };
    return &desc;
}

// Dromed.exe 0x004F6E50 (0x006D4560)
const sPropertyTypeDesc *cNullProperty::DescribeType()
{
    static const sPropertyTypeDesc desc = { "None", 0 };
    return &desc;
}
