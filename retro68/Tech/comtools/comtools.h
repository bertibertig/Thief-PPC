// Thief PPC: the COM basics of the Looking Glass tech libraries
// (x:\prj\tech\h\comtools.h and lg's GUID macros). GUID, IUnknown and the
// result codes come from the platform layer's win32.h (objbase.h). The
// engine's subsystems are COM objects in one application aggregate
// (comtools\genagg.cpp, lg\appagg.cpp) and find each other by interface
// ID.
//
// GUIDs only identify interfaces in memory (nothing stores them in files),
// so the port's IDs follow lg's pattern: DEFINE_LG_GUID(name, id) is
// { id, 0x7A8B, 0x11DA, 83 48 00 AA 00 A8 2B 51 } (the tail of the
// original's IIDs, e.g. IID_IAggregateMemberControl at 0x006970F8); the
// ids are the port's own.
#ifndef COMTOOLS_H
#define COMTOOLS_H

#include "lg.h"

#ifdef __cplusplus

#define DEFINE_LG_GUID(name, id) \
    extern "C" const GUID name = { (id), 0x7A8B, 0x11DA, { 0x83, 0x48, 0x00, 0xAA, 0x00, 0xA8, 0x2B, 0x51 } }
#define DECLARE_LG_GUID(name) extern "C" const GUID name

inline int IsEqualGUID(const GUID *left, const GUID *right)
{
    return memcmp(left, right, sizeof(GUID)) == 0;
}

DECLARE_LG_GUID(IID_IUnknown);
// objbase's all-zero GUID (genagg.cpp).
DECLARE_LG_GUID(GUID_NULL);

#define SafeRelease(p)          \
    do {                        \
        if ((p) != NULL) {      \
            (p)->Release();     \
            (p) = NULL;         \
        }                       \
    } while (0)

#endif

#endif
