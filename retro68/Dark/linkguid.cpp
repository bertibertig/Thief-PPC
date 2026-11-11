// Thief PPC: src\object\linkguid.c: the interface IDs of the link system
// (a data-only module in Dromed.exe). IID_IRelation, IID_ILinkStore and
// IID_ILinkDataStore are defined with their classes.

#include "linkman.h"
#include "linkqdb.h"
#include "lnkquery.h"

DEFINE_LG_GUID(IID_ILinkManager, 0x303);
DEFINE_LG_GUID(IID_ILinkManagerInternal, 0x312);
DEFINE_LG_GUID(IID_ILinkQuery, 0x314);
DEFINE_LG_GUID(IID_ILinkQueryDatabase, 0x315);
