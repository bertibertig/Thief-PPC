// Thief PPC: x:\prj\tech\libsrc\script\scrptmsg.h (and scrptmsg.cpp): the
// script message, a reference counted persistent object.
//
// 1.37's sScrMsg is 0x38 bytes: IUnknown vtable +0x00, references +0x04,
// sPersistent vtable +0x08, from +0x0C, to +0x10, message (strdup'ed name)
// +0x14, time +0x18, flags +0x1C, data +0x20, data2 +0x28, data3 +0x30.
// sScrTimerMsg (0x3C) adds the timer's name (cScrStr) at +0x38; its
// message name is "Timer". Persistence (version 1 each): int version,
// from, to, message, time, flags, data, data2, data3; the timer message
// then int version and the name.
#ifndef SCRPTMSG_H
#define SCRPTMSG_H

#include "comtools.h"
#include "persist.h"
#include "scrpttyp.h"

typedef int ObjID;

#define kScrMsgNameMax 31

enum eScrMsgFlags {
    kSMF_MsgSent = 0x01,  // SendMessage has run
    kSMF_MsgBlock = 0x02  // a script stops the dispatch to the object's later scripts
};

#define kScrMsgVer 1
#define kScrTimerMsgVer 1

struct sScrMsg : public IUnknown, public sPersistent {
    sScrMsg() : from(0), to(0), message(NULL), time(0), flags(0), m_nRefs(1) {}
    sScrMsg(ObjID toWhom, const char *pszMessage)
        : from(0), to(toWhom), message(DupName(pszMessage)), time(0), flags(0), m_nRefs(1)
    {
    }
    sScrMsg(ObjID fromWhom, ObjID toWhom, const char *pszMessage, const cMultiParm &initData)
        : from(fromWhom), to(toWhom), message(DupName(pszMessage)), time(0), flags(0), data(initData), m_nRefs(1)
    {
    }
    sScrMsg(ObjID fromWhom, ObjID toWhom, const char *pszMessage, const cMultiParm &initData,
            const cMultiParm &initData2, const cMultiParm &initData3)
        : from(fromWhom), to(toWhom), message(DupName(pszMessage)), time(0), flags(0), data(initData),
          data2(initData2), data3(initData3), m_nRefs(1)
    {
    }
    virtual ~sScrMsg()
    {
        if (message != NULL)
            free((void *)message);
    }

    // cCTUnaggregated<IUnknown, &IID_IUnknown>: deletes itself at 0.
    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release()
    {
        ULONG refs = --m_nRefs;

        if (refs == 0)
            delete this;
        return refs;
    }

    PERSIST_DECLARE_PERSISTENT();

    ObjID from;
    ObjID to;
    const char *message;
    ulong time;
    int flags;
    cMultiParm data;
    cMultiParm data2;
    cMultiParm data3;

protected:
    static char *DupName(const char *pszMessage)
    {
        char *p = (char *)malloc(strlen(pszMessage) + 1);

        strcpy(p, pszMessage);
        return p;
    }
    // The version field: written as given, the read value returned.
    int PersistentVersion(int version)
    {
        PersistentLE32(&version);
        return version;
    }

private:
    ULONG m_nRefs;

    sScrMsg(const sScrMsg &);
    sScrMsg &operator=(const sScrMsg &);
};

struct sScrTimerMsg : public sScrMsg {
    sScrTimerMsg() {}
    sScrTimerMsg(ObjID toWhom, const char *pszName, const cMultiParm &initData)
        : sScrMsg(toWhom, "Timer"), name(pszName)
    {
        data = initData;
    }

    PERSIST_DECLARE_PERSISTENT();

    cScrStr name;
};

#endif
