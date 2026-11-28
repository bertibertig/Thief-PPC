// Thief PPC: src\script\linkscpt.h: the link script services and the
// link types the scripts use.
//
// - linkkind: a relation ID made from the relation's name ("~Name" is
//   the inverse). 1.37 has two constructors of the same meaning: the
//   engine's (Dromed.exe 0x004C99A0, through the link manager) and the
//   script modules' (miss01.osm 0x10046B50, through
//   ILinkToolsScriptService::LinkKindNamed, which runs the engine's). The
//   port has the engine's for both.
// - linkref: a LinkID (1.37's class link, renamed: POSIX has a
//   function link()). linkset: a link query the scripts walk.
// - ILinkScriptService ("Link"), slot order of cLinkSrv's vtable
//   (0x00685130): Create 0x14, Destroy, AnyExist 0x1C, GetAll 0x20,
//   GetOne 0x24, BroadcastOnAllLinks (without data) 0x28, (with data)
//   0x2C, CreateMany 0x30, DestroyMany, GetAllInherited 0x38,
//   GetAllInheritedSingle 0x3C. LG's IID 0xEE (0x00685110).
// - ILinkToolsScriptService ("LinkTools", vtable 0x006851C0):
//   LinkKindNamed 0x14, LinkKindName, LinkGet 0x1C, LinkGetData 0x20,
//   LinkSetData 0x24. LG's IID 0xEF (0x00685120).
#ifndef LINKSCPT_H
#define LINKSCPT_H

#include "linkbase.h"
#include "lnkquery.h"
#include "objscrt.h"
#include "scrptsrv.h"
#include "scrpttyp.h"

DECLARE_LG_GUID(IID_ILinkScriptService);
DECLARE_LG_GUID(IID_ILinkToolsScriptService);

class linkkind {
public:
    linkkind(RelationID id = 0) : m_id(id) {}
    // Dromed.exe 0x004C99A0: a CriticalMsg when no relation has the name.
    linkkind(const char *pszName);
    operator RelationID() const { return m_id; }

private:
    long m_id;
};

class linkref {
public:
    linkref(LinkID id = 0) : m_id(id) {}
    operator LinkID() const { return m_id; }

private:
    LinkID m_id;
};

// A link query held by the script (one reference).
class linkset {
public:
    linkset(ILinkQuery *query = NULL) : m_pQuery(query)
    {
        if (m_pQuery != NULL)
            m_pQuery->AddRef();
    }
    linkset(const linkset &other) : m_pQuery(other.m_pQuery)
    {
        if (m_pQuery != NULL)
            m_pQuery->AddRef();
    }
    ~linkset() { SafeRelease(m_pQuery); }
    const linkset &operator=(const linkset &other)
    {
        if (other.m_pQuery != NULL)
            other.m_pQuery->AddRef();
        SafeRelease(m_pQuery);
        m_pQuery = other.m_pQuery;
        return *this;
    }
    true_bool AnyLinksLeft() const { return true_bool(m_pQuery != NULL && !m_pQuery->Done()); }
    linkref Link() const { return linkref(m_pQuery != NULL ? m_pQuery->ID() : 0); }
    void NextLink()
    {
        if (m_pQuery != NULL)
            m_pQuery->Next();
    }

private:
    ILinkQuery *m_pQuery;
};

struct ILinkScriptService : public IAutoScriptService {
    virtual linkref Create(linkkind kind, object from, object to) = 0;
    virtual HRESULT Destroy(linkref destroyLink) = 0;
    virtual true_bool AnyExist(linkkind kind, object from, object to) = 0;
    virtual linkset GetAll(linkkind kind, object from, object to) = 0;
    virtual linkref GetOne(linkkind kind, object from, object to) = 0;
    virtual HRESULT BroadcastOnAllLinks(const object &self, const char *pszMessage, linkkind recipients) = 0;
    virtual HRESULT BroadcastOnAllLinks(const object &self, const char *pszMessage, linkkind recipients,
                                        const cMultiParm &linkData) = 0;
    virtual HRESULT CreateMany(linkkind kind, const cScrStr &from, const cScrStr &to) = 0;
    virtual HRESULT DestroyMany(linkkind kind, const cScrStr &from, const cScrStr &to) = 0;
    virtual linkset GetAllInherited(linkkind kind, object from, object to) = 0;
    virtual linkset GetAllInheritedSingle(linkkind kind, object from, object to) = 0;
};

struct ILinkToolsScriptService : public IAutoScriptService {
    virtual long LinkKindNamed(const char *pszName) = 0;
    virtual cScrStr LinkKindName(long id) = 0;
    virtual HRESULT LinkGet(long id, sLink &l) = 0;
    virtual cMultiParm LinkGetData(long id, const char *pszField) = 0;
    virtual HRESULT LinkSetData(long id, const char *pszField, const cMultiParm &value) = 0;
};

#endif
