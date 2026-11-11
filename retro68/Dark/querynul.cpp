// Thief PPC: src\object\querynul.cpp: the empty link query.

#include "lnkquery.h"

class cNullLinkQuery : public cUnknownLinkQuery {
public:
    // Dromed.exe 0x004EF1B0, 0x004EF1C0; the other slots are folded
    // E_FAIL / 0 returns.
    virtual int Done() { return TRUE; }
    virtual HRESULT Link(sLink *) { return E_FAIL; }
    virtual LinkID ID() { return LINKID_NULL; }
    virtual void *Data() { return NULL; }
    virtual HRESULT Next() { return E_FAIL; }
    // Dromed.exe 0x004EF1F0
    virtual ILinkQuery *Inverse()
    {
        AddRef();
        return this;
    }
};

// Dromed.exe 0x004EF1D0
ILinkQuery *CreateEmptyLinkQuery()
{
    return new cNullLinkQuery;
}
