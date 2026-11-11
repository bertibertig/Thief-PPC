// Thief PPC: src\object\traitprp.cpp.

#include "traitprp.h"

#include "propface.h"
#include "propstor.h"

// Dromed.exe 0x007E0D10
static IPropertyStore *gDonorTypeStore;

// Dromed.exe 0x004FB500: DonorType lives in an array store over the whole
// object range (a cGenericArrayPropertyStore); the property manager keeps
// both properties.
void TraitPropertiesInit()
{
    static const sPropertyDesc donorTypeDesc = { PROP_DONOR_TYPE_NAME, 0xC1 };
    static const sPropertyDesc symNameDesc = { PROP_SYMNAME_NAME, 0xC1 };
    IIntProperty *donorType;
    IInvStringProperty *symName;

    gDonorTypeStore = CreateGenericPropertyStore(kPropertyImplBigArray, NULL);
    donorType = CreateIntPropertyFromStore(&donorTypeDesc, gDonorTypeStore);
    SafeRelease(donorType);
    symName = CreateInvStringProperty(&symNameDesc, kPropertyImplHash);
    SafeRelease(symName);
}

// Dromed.exe 0x004FB570
void TraitPropertiesTerm()
{
    SafeRelease(gDonorTypeStore);
}
