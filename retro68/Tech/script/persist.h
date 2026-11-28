// Thief PPC: x:\prj\tech\libsrc\script\persist.h (and persist.cpp): the
// script system's persistence: a persistent object reads and writes its
// fields through an IO function, and PersistReadWrite saves an object
// with its type name so that loading can make it from a registered
// factory.
//
// 1.37's format, all integers little-endian (the port swaps explicitly,
// field by field):
//   object (PersistReadWrite): char typeName[32], then Persistence()
//   int, ulong, float: 4 bytes
//   string (const char * and cScrStr): int length, length chars (no NUL)
//   cMultiParm: int type, then int/float 4 bytes, string as above,
//               vector 3 floats (12 bytes), undefined nothing
// The vtable of sPersistent in 1.37: 0x00 destructor, 0x04 Persistence,
// 0x08 GetName.
#ifndef PERSIST_H
#define PERSIST_H

#include "lg.h"
#include "scrpttyp.h"

#define kPersistNameMax 31

// Returns the bytes read or written.
typedef int (*tPersistIOFunc)(void *pContext, void *p, uint size);

struct sPersistent {
    virtual ~sPersistent() {}
    virtual BOOL Persistence() { return FALSE; }
    virtual const char *GetName() { return "no factory"; }

    BOOL ReadWrite(tPersistIOFunc pfnIO, void *pContextIO, BOOL fReading)
    {
        gm_pContextIO = pContextIO;
        gm_pfnIO = pfnIO;
        gm_fReading = fReading;
        return Persistence();
    }
    BOOL Reading() { return gm_fReading; }

    BOOL Persistent(cScrStr &s);
    BOOL Persistent(const char *&psz);
    BOOL Persistent(cMultiParm &parm);
    BOOL Persistent(int &value) { return PersistentLE32(&value); }
    BOOL Persistent(ulong &value) { return PersistentLE32(&value); }
    BOOL Persistent(float &value) { return PersistentLE32(&value); }
    BOOL Persistent(mxs_vector &v);

    // A 4-byte field in its little-endian form (any 4-byte type).
    static BOOL PersistentLE32(void *p);
    // One 4-byte field through a given IO function (cScriptMan::SaveLoad
    // calls the function directly for its counts and timer fields).
    static BOOL IOLE32(tPersistIOFunc pfnIO, void *pContextIO, BOOL fReading, void *p);

protected:
    static tPersistIOFunc gm_pfnIO;
    static void *gm_pContextIO;
    static BOOL gm_fReading;
};

typedef sPersistent *(*tPersistFactory)();

// The factories, a list built by static constructors (newest first).
struct sPersistReg {
    sPersistReg(tPersistFactory pfnFactory, const char *pszName);

    tPersistFactory m_pfnFactory;
    const char *m_pszName;
    sPersistReg *m_pNext;
};

extern sPersistReg *g_pPersistFactoryList;

sPersistent *PersistReadWrite(sPersistent *p, tPersistIOFunc pfnIO, void *pContextIO, BOOL fReading);
sPersistReg *PersistLookupReg(const char *pszName);

// PERSIST_IMPLEMENT(STR): the factory g_PersistFactory<STR>, its
// registration and GetName.
#define PERSIST_DECLARE_PERSISTENT() \
    virtual const char *GetName();   \
    virtual BOOL Persistence()

#endif
