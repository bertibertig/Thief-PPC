// Thief PPC: x:\prj\tech\libsrc\script\persist.cpp (Dromed.exe module
// persist.obj): the persistent fields and PersistReadWrite. The format is
// in persist.h.

#include "persist.h"

tPersistIOFunc sPersistent::gm_pfnIO;
void *sPersistent::gm_pContextIO;
BOOL sPersistent::gm_fReading;

sPersistReg *g_pPersistFactoryList;

sPersistReg::sPersistReg(tPersistFactory pfnFactory, const char *pszName)
    : m_pfnFactory(pfnFactory), m_pszName(pszName)
{
    m_pNext = g_pPersistFactoryList;
    g_pPersistFactoryList = this;
}

BOOL sPersistent::IOLE32(tPersistIOFunc pfnIO, void *pContextIO, BOOL fReading, void *p)
{
    uchar bytes[4];
    uint value;
    int result;

    if (!fReading) {
        memcpy(&value, p, 4);
        ThiefWriteLE32(bytes, value);
    }
    result = pfnIO(pContextIO, bytes, 4);
    if (fReading) {
        value = ThiefReadLE32(bytes);
        memcpy(p, &value, 4);
    }
    return result == 4;
}

BOOL sPersistent::PersistentLE32(void *p)
{
    return IOLE32(gm_pfnIO, gm_pContextIO, gm_fReading, p);
}

BOOL sPersistent::Persistent(mxs_vector &v)
{
    BOOL ok = PersistentLE32(&v.x);

    ok = PersistentLE32(&v.y) && ok;
    return PersistentLE32(&v.z) && ok;
}

// Dromed.exe 0x00630820: the length, then the characters; loading reads
// into a temporary string and assigns it (an empty one when the length
// is 0).
BOOL sPersistent::Persistent(cScrStr &s)
{
    int length;
    BOOL ok;

    if (!gm_fReading) {
        length = (int)strlen(s);
        ok = PersistentLE32(&length);
        if (length == 0)
            return ok;
        return ok && gm_pfnIO(gm_pContextIO, (void *)(const char *)s, (uint)length) == length;
    }
    ok = PersistentLE32(&length);
    if (length == 0) {
        s = "";
        return ok;
    }
    if (ok && length > 0) {
        char *buffer = (char *)malloc((uint)length + 1);

        ok = gm_pfnIO(gm_pContextIO, buffer, (uint)length) == length;
        buffer[length] = 0;
        s = buffer;
        free(buffer);
    } else {
        s = "";
        ok = FALSE;
    }
    return ok;
}

// Dromed.exe 0x006309B0: as cScrStr, NULL is saved as length 0; loading
// mallocs length + 1 bytes (the old pointer is not freed: the callers
// load into fresh objects).
BOOL sPersistent::Persistent(const char *&psz)
{
    int length;
    BOOL ok;

    if (gm_fReading) {
        char *buffer;

        ok = PersistentLE32(&length);
        if (!ok || length < 0)
            length = 0;
        buffer = (char *)malloc((uint)length + 1);
        if (length != 0 && ok)
            ok = gm_pfnIO(gm_pContextIO, buffer, (uint)length) == length;
        buffer[length] = 0;
        psz = buffer;
        return ok;
    }
    length = psz != NULL ? (int)strlen(psz) : 0;
    ok = PersistentLE32(&length);
    if (length == 0)
        return ok;
    return ok && gm_pfnIO(gm_pContextIO, (void *)psz, (uint)length) == length;
}

// Dromed.exe 0x00630AB0: loading clears the parm first. 1.37 reads a
// vector into a stack copy of the parm's old vector (its loaded vector is
// lost and the parm keeps a freed pointer); the port reads it into a new
// vector, which consumes the same 12 bytes.
BOOL sPersistent::Persistent(cMultiParm &parm)
{
    if (gm_fReading)
        ClearParm(&parm);
    if (!PersistentLE32(&parm.type))
        return FALSE;
    switch (parm.type) {
    case kMT_Undef:
        return TRUE;
    case kMT_Int:
    case kMT_Float:
        return PersistentLE32(&parm.i);
    case kMT_String:
        return Persistent(*(const char **)&parm.psz);
    case kMT_Vector:
        if (gm_fReading)
            parm.pVec = (mxs_vector *)malloc(sizeof(mxs_vector));
        return Persistent(*parm.pVec);
    default:
        return FALSE;
    }
}

// The factory registered under a type name.
sPersistReg *PersistLookupReg(const char *pszName)
{
    sPersistReg *reg;

    for (reg = g_pPersistFactoryList; reg != NULL; reg = reg->m_pNext) {
        if (strcmp(reg->m_pszName, pszName) == 0)
            break;
    }
    return reg;
}

// Dromed.exe 0x00630BD0: the type name in 32 bytes, then the object's
// fields; loading makes the object from the name's factory (an unknown
// name is a CriticalMsg and leaves p as it was). The port pads the name
// with zeros (1.37 writes what is on the stack after it).
sPersistent *PersistReadWrite(sPersistent *p, tPersistIOFunc pfnIO, void *pContextIO, BOOL fReading)
{
    char typeName[kPersistNameMax + 1];
    sPersistReg *reg;

    memset(typeName, 0, sizeof(typeName));
    if (!fReading)
        strncpy(typeName, p->GetName(), kPersistNameMax);
    pfnIO(pContextIO, typeName, kPersistNameMax + 1);
    typeName[kPersistNameMax] = 0;
    reg = PersistLookupReg(typeName);
    if (reg == NULL) {
        CriticalMsg(LogFmt("PersistReadWriteNamed: type %s not registered", typeName),
                    "r:\\prj\\campatch\\libsrc\\script\\persist.cpp", 0xB3);
        return p;
    }
    if (fReading)
        p = reg->m_pfnFactory();
    p->ReadWrite(pfnIO, pContextIO, fReading);
    return p;
}
