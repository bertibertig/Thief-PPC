// Thief PPC: src\framewrk\dispbase.h: a dispatcher's message and listener
// (the template cDispatch in idispat_.h; the sim manager is one). A
// listener gets the messages whose kind is in its interests.
#ifndef DISPBASE_H
#define DISPBASE_H

#include "comtools.h"

struct sDispatchMsg {
    ulong kind; // one bit
    ulong data;
};

struct sDispatchListenerDesc;
typedef void (*tDispatchListenerFunc)(const sDispatchMsg *msg, const sDispatchListenerDesc *desc);

// 16 bytes, as 1.37's (Listen copies it).
struct sDispatchListenerDesc {
    const GUID *pID;
    ulong interests;
    tDispatchListenerFunc func;
    void *data;
};

#endif
