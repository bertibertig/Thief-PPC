// Thief PPC: src\script\linkscpt.cpp (Dromed.exe module linkscpt.obj):
// the link and link tools script services (linkscpt.h), static services
// registered with the script manager, and the engine's linkkind
// constructor. The link manager comes from the aggregate once
// (FUN_004C9A00 caches it in a static).
//
// Reconstructed: Create, Destroy, AnyExist, GetAll, GetOne, both
// broadcasts; LinkKindNamed, LinkKindName, LinkGet, LinkGetData/
// LinkSetData (1.37's link::GetData/SetData: a field of the link's data
// by the structure description registered under the relation's data type
// name). Not ported yet (logged no-ops, no reconstructed script calls
// them): CreateMany/DestroyMany (the object set parser),
// GetAllInherited/GetAllInheritedSingle (the donor queries over links).

#include "linkscpt.h"

#include "appagg.h"
#include "linkman.h"
#include "relation.h"
#include "scrptapi.h"
#include "sdesparm.h"
#include "sdestool.h"

#include <string.h>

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

// Dromed.exe 0x004C9B90: the structure description tools, looked up once.
static IStructDescTools *SdescTools()
{
    static IStructDescTools *s_pTools;

    if (s_pTools == NULL)
        s_pTools = AppGetObj(IStructDescTools);
    return s_pTools;
}

// The field named pszField of the description (case-insensitive), its
// only one for NULL (a CriticalMsg when it has more); NULL and a
// CriticalMsg when there is none of the name.
static const sFieldDesc *LinkDataField(IRelation *rel, const sStructDesc *sdesc, const char *pszField, int lineMulti,
                                       const char *multiFmt, int lineNone, const char *noneFmt)
{
    int i;

    if (pszField == NULL) {
        if (sdesc->nfields != 1)
            CriticalMsg(LogFmt(multiFmt, rel->Describe()->name), kFile, lineMulti);
        return &sdesc->fields[0];
    }
    for (i = 0; i < sdesc->nfields; ++i) {
        if (strcasecmp(pszField, sdesc->fields[i].name) == 0)
            return &sdesc->fields[i];
    }
    CriticalMsg(LogFmt(noneFmt, rel->Describe()->name, pszField), kFile, lineNone);
    return NULL;
}

// Dromed.exe 0x004C9A20 (link::GetData): int 0 for a link without data
// or a relation whose data type has no description (port: also for an
// unknown field, after the CriticalMsg).
static cMultiParm LinkDataGet(LinkID id, const char *pszField)
{
    IRelation *rel = LinkMan()->GetRelation(LINKID_RELATION(id));
    const sStructDesc *sdesc;
    const sFieldDesc *field;
    cMultiParm result(0);
    void *data;

    data = rel->GetData(id);
    if (data != NULL) {
        sdesc = SdescTools()->Lookup(rel->DescribeData()->type);
        if (sdesc != NULL) {
            field = LinkDataField(rel, sdesc, pszField, 0x63, "%s links have more than one data field.", 0x6F,
                                  "%s links have no data field named %s.");
            if (field != NULL)
                result = GetParmFromField(field, data);
        }
    }
    SafeRelease(rel);
    return result;
}

// Dromed.exe 0x004C9BB0 (link::SetData): the field into a copy of the
// link's data (blank when it has none; port: zeroed), set on the link.
static void LinkDataSet(LinkID id, const char *pszField, const cMultiParm &value)
{
    IRelation *rel = LinkMan()->GetRelation(LINKID_RELATION(id));
    const sRelationDataDesc *ddesc = rel->DescribeData();
    const sStructDesc *sdesc;
    const sFieldDesc *field;
    char *buf;
    void *data;

    sdesc = SdescTools()->Lookup(ddesc->type);
    if (sdesc == NULL) {
        CriticalMsg(LogFmt("%s links have unknown data type.", rel->Describe()->name), kFile, 0x87);
        SafeRelease(rel);
        return;
    }
    field = LinkDataField(rel, sdesc, pszField, 0x8A, "Relation %s has more than one data field.", 0x96,
                          "%s links have no field named %s.");
    if (field != NULL) {
        buf = new char[ddesc->size];
        data = rel->GetData(id);
        if (data != NULL)
            memcpy(buf, data, ddesc->size);
        else
            memset(buf, 0, ddesc->size);
        SetFieldFromParm(field, buf, value);
        rel->SetData(id, buf);
        delete[] buf;
    }
    SafeRelease(rel);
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

// BroadcastOnAllLinks' comparison of a link's data with the caller's.
static int SameData(const cMultiParm &a, const cMultiParm &b)
{
    switch (a.type) {
    case kMT_Int:
        return b.type == kMT_Int ? a.i == b.i : b.type == kMT_Float && (float)a.i == b.f;
    case kMT_Float:
        return b.type == kMT_Float ? a.f == b.f : b.type == kMT_Int && (float)b.i == a.f;
    case kMT_String:
        return b.type == kMT_String && a.psz != NULL && b.psz != NULL && strcmp(a.psz, b.psz) == 0;
    case kMT_Vector:
        return b.type == kMT_Vector && a.pVec->x == b.pVec->x && a.pVec->y == b.pVec->y && a.pVec->z == b.pVec->z;
    }
    return FALSE;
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

    // Dromed.exe 0x004C9EE0: as above, to the links without data and those
    // whose data equals linkdata (an int and a float by value, strings
    // with strcmp, vectors by their components), linkdata the message's
    // first datum.
    virtual HRESULT BroadcastOnAllLinks(const object &self, const char *pszMessage, linkkind recipients,
                                        const cMultiParm &linkdata)
    {
        ILinkManager *linkMan = AppGetObj(ILinkManager);
        IScriptMan *scriptMan = AppGetObj(IScriptMan);

        if (linkMan->AnyLinks(recipients, self, 0)) {
            ILinkQuery *query = linkMan->Query(self, 0, recipients);
            sLink l;

            for (; !query->Done(); query->Next()) {
                if (query->Data() != NULL && !SameData(LinkDataGet(query->ID(), NULL), linkdata))
                    continue;
                query->Link(&l);
                scriptMan->PostMessage2(self, l.dest, pszMessage, linkdata, cMultiParm(), cMultiParm());
            }
            SafeRelease(query);
        }
        SafeRelease(scriptMan);
        SafeRelease(linkMan);
        return S_OK;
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

    // Dromed.exe 0x004CA850
    virtual cMultiParm LinkGetData(long id, const char *pszField) { return LinkDataGet(id, pszField); }

    // Dromed.exe 0x004CA880: S_OK.
    virtual HRESULT LinkSetData(long id, const char *pszField, const cMultiParm &value)
    {
        LinkDataSet(id, pszField, value);
        return S_OK;
    }
};

static cLinkSrv g_LinkSrvScriptService;
static sScrSrvRegData g_LinkSrvScrSrvRegData(&g_LinkSrvScriptService, &IID_ILinkScriptService);
static cLinkToolsSrv g_LinkToolsSrvScriptService;
static sScrSrvRegData g_LinkToolsSrvScrSrvRegData(&g_LinkToolsSrvScriptService, &IID_ILinkToolsScriptService);
