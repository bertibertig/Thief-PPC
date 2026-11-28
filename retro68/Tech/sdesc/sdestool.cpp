// Thief PPC: x:\prj\tech\libsrc\sdesc\sdestool.cpp (Dromed.exe module
// sdestool.obj): cSdescTools, IStructDescTools in the application
// aggregate (sdestool.h). The registry is a cHashTable<const char *,
// const sStructDesc *> keyed by the description's name (HashString,
// strcmp), the table at +0x14 of the 0x48-byte object.
//
// Reconstructed: GetFieldNamed, ParseField, UnparseField, IsSimple,
// SetIntegral, GetIntegral, Lookup, Register, ClearRegistry, the
// aggregate control (End clears the registry). Not ported (no caller in
// the port; log once, fail): ParseSimple, UnparseSimple, ParseFull,
// UnparseFull, Dump.

#include "sdestool.h"

#include <stdio.h>

#include "aggmemb.h"
#include "appagg.h"
#include "hashpp.h"
#include "sdesc.h"

DEFINE_LG_GUID(IID_IStructDescTools, 0xBD);

#define SDESC_NOT_PORTED(name)                                                   \
    do {                                                                         \
        static BOOL s_bLogged;                                                   \
        if (!s_bLogged) {                                                        \
            s_bLogged = TRUE;                                                    \
            ThiefLogAlways("sdesc: IStructDescTools::%s is not ported yet", name); \
        }                                                                        \
    } while (0)

class cSdescTools : public IStructDescTools {
public:
    cSdescTools(IUnknown *outer);
    virtual ~cSdescTools() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject) { return m_pOuter->QueryInterface(id, ppObject); }
    virtual ULONG AddRef() { return m_pOuter->AddRef(); }
    virtual ULONG Release() { return m_pOuter->Release(); }

    // Dromed.exe 0x00633FE0
    virtual const sFieldDesc *GetFieldNamed(const sStructDesc *desc, const char *field)
    {
        return StructDescFindField(desc, field);
    }

    // Dromed.exe 0x00634000
    virtual HRESULT ParseField(const sFieldDesc *fdesc, const char *string, void *struc)
    {
        // 1.37 passes 1 for the structure (only checked against NULL).
        return StructStringToField((char *)struc, (const sStructDesc *)1, fdesc, string) ? S_OK : S_FALSE;
    }

    // Dromed.exe 0x00634030: through a buffer of at least 1024 bytes,
    // the field's size and buflen (port: one byte more for the String
    // type's terminator), cut to buflen - 1 characters.
    virtual HRESULT UnparseField(const sFieldDesc *fdesc, const void *struc, char *string, int buflen)
    {
        int size = 0x400;
        char *buf;
        BOOL ok;

        if ((int)fdesc->size > size)
            size = (int)fdesc->size;
        if (buflen > size)
            size = buflen;
        buf = new char[size + 1];
        buf[0] = '\0';
        ok = StructFieldToString((const char *)struc, (const sStructDesc *)1, fdesc, buf);
        if (ok) {
            strncpy(string, buf, buflen);
            string[buflen - 1] = '\0';
        }
        delete[] buf;
        return ok ? S_OK : S_FALSE;
    }

    // Dromed.exe 0x00634110
    virtual BOOL IsSimple(const sStructDesc *desc) { return StructDescIsSimple(desc); }

    // Dromed.exe 0x00634120 (not ported)
    virtual BOOL ParseSimple(const sStructDesc *, const char *, void *)
    {
        SDESC_NOT_PORTED("ParseSimple");
        return FALSE;
    }

    // Dromed.exe 0x00634140 (not ported)
    virtual BOOL UnparseSimple(const sStructDesc *, const void *, char *buf, int len)
    {
        SDESC_NOT_PORTED("UnparseSimple");
        if (len > 0)
            buf[0] = '\0';
        return FALSE;
    }

    // Dromed.exe 0x006341C0 (not ported)
    virtual BOOL ParseFull(const sStructDesc *, const char *, void *)
    {
        SDESC_NOT_PORTED("ParseFull");
        return FALSE;
    }

    // Dromed.exe 0x006341E0 (not ported)
    virtual BOOL UnparseFull(const sStructDesc *, const void *, char *out, int buflen)
    {
        SDESC_NOT_PORTED("UnparseFull");
        if (buflen > 0)
            out[0] = '\0';
        return FALSE;
    }

    // Dromed.exe 0x006341A0 (not ported)
    virtual HRESULT Dump(const sStructDesc *, const void *)
    {
        SDESC_NOT_PORTED("Dump");
        return S_OK;
    }

    // Dromed.exe 0x006340A0
    virtual HRESULT SetIntegral(const sFieldDesc *fdesc, long value, void *struc)
    {
        sd_stuff_from_long((char *)struc + fdesc->offset, value, fdesc->size);
        return S_OK;
    }

    // Dromed.exe 0x006340D0
    virtual HRESULT GetIntegral(const sFieldDesc *fdesc, const void *struc, long *value)
    {
        *value = sd_cast_to_long((const char *)struc + fdesc->offset, fdesc->size,
                                 (fdesc->flags & kFieldFlagUnsigned) == 0);
        return S_OK;
    }

    // Dromed.exe 0x00634200
    virtual const sStructDesc *Lookup(const char *name) { return m_Registry.Search(name); }

    // Dromed.exe 0x006342F0: a second description of a name replaces the
    // first (1.37's config spew "sdesctab" is left out).
    virtual HRESULT Register(const sStructDesc *desc)
    {
        m_Registry.Set(desc->name, desc);
        return S_OK;
    }

    // Dromed.exe 0x00634570
    virtual HRESULT ClearRegistry()
    {
        m_Registry.Clear();
        return S_OK;
    }

private:
    // Dromed.exe 0x00633E80
    static HRESULT ControlRelease(void *tools)
    {
        delete (cSdescTools *)tools;
        return S_OK;
    }
    // Dromed.exe 0x00633E60
    static HRESULT ControlEnd(void *tools)
    {
        return ((cSdescTools *)tools)->ClearRegistry();
    }

    IUnknown *m_pOuter;
    cHashTable<const char *, const sStructDesc *, cStringHashFunctions> m_Registry; // +0x14
};

// Dromed.exe 0x00633EE0
cSdescTools::cSdescTools(IUnknown *outer) : m_pOuter(outer)
{
    sAggAddInfo info;

    if (outer != NULL) {
        info.pID = &IID_IStructDescTools;
        info.pszName = "IID_IStructDescTools";
        info.pAggregated = this;
        info.pControl = CreateComplexAggregateControl(this, ControlRelease, NULL, NULL, NULL, ControlEnd, NULL);
        info.controlPriority = 0x4000;
        info.pControlConstraints = NULL;
        AddToAggregate(outer, &info, 1);
        info.pControl->Release();
    }
}

// Dromed.exe 0x00634610
void SdescToolsCreate()
{
    IUnknown *outer = AppGetObj(IUnknown);

    new cSdescTools(outer);
    SafeRelease(outer);
}

void StructDescRegister(const sStructDesc *desc)
{
    IStructDescTools *tools = AppGetObj(IStructDescTools);

    tools->Register(desc);
    SafeRelease(tools);
}
