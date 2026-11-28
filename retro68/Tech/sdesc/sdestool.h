// Thief PPC: x:\prj\tech\libsrc\sdesc\sdestool.h: IStructDescTools, the
// structure descriptions as an aggregate member (sdestool.cpp): the
// registry of descriptions by type name and their fields as integers and
// text. Slot order of cSdescTools' vtable in 1.37: GetFieldNamed 0x0C,
// ParseField 0x10, UnparseField 0x14, IsSimple 0x18, ParseSimple 0x1C,
// UnparseSimple 0x20, ParseFull 0x24, UnparseFull 0x28, Dump 0x2C,
// SetIntegral 0x30, GetIntegral 0x34, Lookup 0x38, Register 0x3C,
// ClearRegistry 0x40.
#ifndef SDESTOOL_H
#define SDESTOOL_H

#include "comtools.h"
#include "sdesbase.h"

DECLARE_LG_GUID(IID_IStructDescTools);

struct IStructDescTools : public IUnknown {
    virtual const sFieldDesc *GetFieldNamed(const sStructDesc *desc, const char *field) = 0;
    // S_OK, or S_FALSE when the field or text is missing.
    virtual HRESULT ParseField(const sFieldDesc *fdesc, const char *string, void *struc) = 0;
    virtual HRESULT UnparseField(const sFieldDesc *fdesc, const void *struc, char *string, int buflen) = 0;
    virtual BOOL IsSimple(const sStructDesc *desc) = 0;
    virtual BOOL ParseSimple(const sStructDesc *desc, const char *string, void *struc) = 0;
    virtual BOOL UnparseSimple(const sStructDesc *desc, const void *struc, char *buf, int len) = 0;
    virtual BOOL ParseFull(const sStructDesc *sdesc, const char *string, void *struc) = 0;
    virtual BOOL UnparseFull(const sStructDesc *sdesc, const void *struc, char *out, int buflen) = 0;
    virtual HRESULT Dump(const sStructDesc *sdesc, const void *struc) = 0;
    virtual HRESULT SetIntegral(const sFieldDesc *fdesc, long value, void *struc) = 0;
    virtual HRESULT GetIntegral(const sFieldDesc *fdesc, const void *struc, long *value) = 0;
    // The description registered under the name (case-sensitive), NULL if none.
    virtual const sStructDesc *Lookup(const char *name) = 0;
    virtual HRESULT Register(const sStructDesc *desc) = 0;
    virtual HRESULT ClearRegistry() = 0;
};

// Dromed.exe 0x00634610: adds the tools to the application aggregate.
void SdescToolsCreate();

// The modules' StructDescRegister: Register through the aggregate.
void StructDescRegister(const sStructDesc *desc);

#endif
