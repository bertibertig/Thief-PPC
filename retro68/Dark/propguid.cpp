// Thief PPC: src\object\propguid.c: the interface IDs of the property
// system (a data-only module in Dromed.exe).

#include "dataops.h"
#include "propface.h"
#include "propman.h"
#include "propstor.h"

DEFINE_LG_GUID(IID_IPropertyManager, 0x302);
DEFINE_LG_GUID(IID_IProperty, 0x306);
DEFINE_LG_GUID(IID_IBoolProperty, 0x307);
DEFINE_LG_GUID(IID_IInvStringProperty, 0x308);
DEFINE_LG_GUID(IID_IStringProperty, 0x309);
DEFINE_LG_GUID(IID_IDataOps, 0x30A);
DEFINE_LG_GUID(IID_IDataOpsFile, 0x30B);
DEFINE_LG_GUID(IID_IPropertyStore, 0x30C);
DEFINE_LG_GUID(IID_IIntProperty, 0x30E);
DEFINE_LG_GUID(IID_IFloatProperty, 0x30F);
DEFINE_LG_GUID(IID_ILabelProperty, 0x310);
DEFINE_LG_GUID(IID_IVectorProperty, 0x311);
