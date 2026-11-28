// Thief PPC: src\script\linkscpt.cpp (Dromed.exe module linkscpt.obj):
// the link and link tools script services (linkscpt.h), static services
// registered with the script manager, and the engine's linkkind
// constructor. The link manager comes from the aggregate once
// (FUN_004C9A00 caches it in a static).
//
// Reconstructed: Create, Destroy, AnyExist, GetAll, GetOne, the
// broadcast without link data; LinkKindNamed, LinkKindName, LinkGet.
// Not ported yet (logged no-ops, no reconstructed script calls them):
// the broadcast filtered by link data, LinkGetData/LinkSetData (both need
// the relations' structure descriptions, sdesc), CreateMany/DestroyMany
// (the object set parser), GetAllInherited/GetAllInheritedSingle (the
// donor queries over links).

#include "linkscpt.h"

#include "appagg.h"
#include "linkman.h"
#include "relation.h"
#include "scrptapi.h"

// LG's interface IDs (0x00685110, 0x00685120 in 1.37).
DEFINE_LG_GUID(IID_ILinkScriptService, 0xEE);
DEFINE_LG_GUID(IID_ILinkToolsScriptService, 0xEF);

static const char kFile[] = "r:\\prj\\campatch\\skup\\campatch\\src\\linkscpt.cpp";

// Dromed.exe 0x004C9A00
static ILinkManager *LinkMan()
{
    static ILinkManager *s_pLinkMan;

    if (s_pLinkMan == NULL)
        s_pLinkMan = AppGetObj(ILinkManager);
    return s_pLinkMan;
}

// Dromed.exe 0x004C99A0: the relation's ID (the null relation's 0 and a
// CriticalMsg when none has the name).
linkkind::linkkind(const char *pszName)
{
    IRelation *rel = LinkMan()->GetRelationNamed(pszName);

    m_id = rel->GetID();
    if (m_id == 0)
        CriticalMsg(LogFmt("%s is not a link flavor", pszName), kFile, 0x3D);
    SafeRelease(rel);
}

class cLinkSrv : public cScriptServiceImplBase<ILinkScriptService, &IID_ILinkScriptService> {
private:
    // Dromed.exe 0x004C9DB0
    virtual linkref Create(linkkind kind, object from, object to) { return linkref(LinkMan()->Add(from, to, kind)); }

    // Dromed.exe 0x004C9DE0
    virtual HRESULT Destroy(linkref destroyLink) { return LinkMan()->Remove(destroyLink); }

    // Dromed.exe 0x004C9E00: a query of the kind between the two (0 for
    // any) that is not done at once.
    virtual true_bool AnyExist(linkkind kind, object from, object to)
    {
        ILinkQuery *query = LinkMan()->Query(from, to, kind);
        true_bool result(!query->Done());

        SafeRelease(query);
        return result;
    }

    // Dromed.exe 0x004C9E50: the query, held by the linkset.
    virtual linkset GetAll(linkkind kind, object from, object to)
    {
        ILinkQuery *query = LinkMan()->Query(from, to, kind);
        linkset result(query);

        SafeRelease(query);
        return result;
    }

    // Dromed.exe 0x004C9E90: the query's first link, 0 when none.
    virtual linkref GetOne(linkkind kind, object from, object to)
    {
        ILinkQuery *query = LinkMan()->Query(from, to, kind);
        linkref result(query->Done() ? 0 : query->ID());

        SafeRelease(query);
        return result;
    }

    // Dromed.exe 0x004CA180: the message posted from self to the
    // destination of each of its links of the kind, its three data the
    // integer 0.
    virtual HRESULT BroadcastOnAllLinks(const object &self, const char *pszMessage, linkkind recipients)
    {
        ILinkManager *linkMan = AppGetObj(ILinkManager);
        IScriptMan *scriptMan = AppGetObj(IScriptMan);

        if (linkMan->AnyLinks(recipients, self, 0)) {
            ILinkQuery *query = linkMan->Query(self, 0, recipients);
            sLink l;

            for (; !query->Done(); query->Next()) {
                query->Link(&l);
                scriptMan->PostMessage2(self, l.dest, pszMessage, cMultiParm(0), cMultiParm(0), cMultiParm(0));
            }
            SafeRelease(query);
        }
        SafeRelease(scriptMan);
        SafeRelease(linkMan);
        return S_OK;
    }

    // Dromed.exe 0x004C9EE0 (not ported: the link data's sdesc)
    virtual HRESULT BroadcastOnAllLinks(const object &, const char *, linkkind, const cMultiParm &)
    {
        SCRSRV_NOT_PORTED("Link.BroadcastOnAllLinks (with link data)");
        return E_FAIL;
    }

    // Dromed.exe 0x004CA2B0 (not ported: the object set parser)
    virtual HRESULT CreateMany(linkkind, const cScrStr &, const cScrStr &)
    {
        SCRSRV_NOT_PORTED("Link.CreateMany");
        return E_FAIL;
    }

    // Dromed.exe 0x004CA430 (not ported: the object set parser)
    virtual HRESULT DestroyMany(linkkind, const cScrStr &, const cScrStr &)
    {
        SCRSRV_NOT_PORTED("Link.DestroyMany");
        return E_FAIL;
    }

    // Dromed.exe 0x004CA600 (not ported)
    virtual linkset GetAllInherited(linkkind, object, object)
    {
        SCRSRV_NOT_PORTED("Link.GetAllInherited");
        return linkset();
    }

    // Dromed.exe 0x004CA660 (not ported)
    virtual linkset GetAllInheritedSingle(linkkind, object, object)
    {
        SCRSRV_NOT_PORTED("Link.GetAllInheritedSingle");
        return linkset();
    }
};

class cLinkToolsSrv : public cScriptServiceImplBase<ILinkToolsScriptService, &IID_ILinkToolsScriptService> {
private:
    // Dromed.exe 0x004CA7A0
    virtual long LinkKindNamed(const char *pszName) { return linkkind(pszName); }

    // Dromed.exe 0x004CA7C0: "" for a relation without a name.
    virtual cScrStr LinkKindName(long id)
    {
        IRelation *rel = LinkMan()->GetRelation((RelationID)id);
        const sRelationDesc *desc;
        cScrStr name;

        if (rel == NULL)
            CriticalMsg(LogFmt("A script referenced non-existent link flavor %d", id), kFile, 0x15A);
        desc = rel->Describe();
        name = desc->name;
        SafeRelease(rel);
        return name;
    }

    // Dromed.exe 0x004CA830: the link manager's Get result as is.
    virtual HRESULT LinkGet(long id, sLink &l) { return LinkMan()->Get(id, &l); }

    // Dromed.exe 0x004CA850 (not ported: the relation's sdesc)
    virtual cMultiParm LinkGetData(long, const char *)
    {
        SCRSRV_NOT_PORTED("LinkTools.LinkGetData");
        return cMultiParm();
    }

    // Dromed.exe 0x004CA880 (not ported: the relation's sdesc)
    virtual HRESULT LinkSetData(long, const char *, const cMultiParm &)
    {
        SCRSRV_NOT_PORTED("LinkTools.LinkSetData");
        return E_FAIL;
    }
};

static cLinkSrv g_LinkSrvScriptService;
static sScrSrvRegData g_LinkSrvScrSrvRegData(&g_LinkSrvScriptService, &IID_ILinkScriptService);
static cLinkToolsSrv g_LinkToolsSrvScriptService;
static sScrSrvRegData g_LinkToolsSrvScrSrvRegData(&g_LinkToolsSrvScriptService, &IID_ILinkToolsScriptService);
