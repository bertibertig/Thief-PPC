// Thief PPC: src\object\netprops.h: the network category of an object
// (shared tree's multiplayer support). Thief's objects are all local.
#ifndef NETPROPS_H
#define NETPROPS_H

#include "objtype.h"

enum {
    kObjNetworkNone = 0
};

// Dromed.exe 0x005445A0
int ObjNetworkCategory(ObjID obj);

#endif
