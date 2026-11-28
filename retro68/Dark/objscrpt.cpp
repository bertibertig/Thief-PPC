// Thief PPC: src\script\objscrpt.cpp (Dromed.exe module objscrpt.obj):
// the object script service (objscrpt.h), a static service registered
// with the script manager. Each method is a thin call into the object
// system or the trait manager, which it gets once from the aggregate
// (FUN_004CAFF0 and FUN_004CB180 cache them in statics in 1.37).
//
// Reconstructed: the creation and naming calls, the metaproperty and
// inheritance queries, transience, Position and Facing. Not ported yet
// (logged no-ops, no reconstructed script calls them): Teleport (object
// physics), AddMetaPropertyToMany / RemoveMetaPropertyFromMany (the
// object set parser) and RenderedThisFrame (the renderer's visibility
// bits).

#include "objscrpt.h"

#include "appagg.h"
#include "iobjsys.h"
#include "objpos.h"
#include "traitman.h"

// LG's interface ID (0x006852B0 in 1.37).
DEFINE_LG_GUID(IID_IObjectScriptService, 0xDF);

static const char kFile[] = "r:\\prj\\campatch\\skup\\campatch\\src\\objscrpt.cpp";

// Dromed.exe 0x004CAFF0
static IObjectSystem *ObjSys()
{
    static IObjectSystem *s_pObjSys;

    if (s_pObjSys == NULL)
        s_pObjSys = AppGetObj(IObjectSystem);
    return s_pObjSys;
}

// Dromed.exe 0x004CB180
static ITraitManager *TraitMan()
{
    static ITraitManager *s_pTraitMan;

    if (s_pTraitMan == NULL)
        s_pTraitMan = AppGetObj(ITraitManager);
    return s_pTraitMan;
}

class cObjectSrv : public cScriptServiceImplBase<IObjectScriptService, &IID_IObjectScriptService> {
public:
    // Dromed.exe 0x004CAFB0: a concrete object of the archetype, its
    // creation left open for property setup.
    virtual object BeginCreate(object archetype)
    {
        if (!ObjSys()->Exists(archetype))
            CriticalMsg("Cloning a non-existent object!", kFile, 0x48);
        return object(ObjSys()->BeginCreate(archetype, kObjectConcrete));
    }

    // Dromed.exe 0x004CB010
    virtual HRESULT EndCreate(object obj) { return ObjSys()->EndCreate(obj); }

    // Dromed.exe 0x004CB030
    virtual object Create(object archetype)
    {
        if (!ObjSys()->Exists(archetype))
            CriticalMsg("Cloning a non-existent object!", kFile, 0x54);
        return object(ObjSys()->Create(archetype, kObjectConcrete));
    }

    // Dromed.exe 0x004CB070
    virtual HRESULT Destroy(object obj) { return ObjSys()->Destroy(obj); }

    // Dromed.exe 0x004CB090
    virtual true_bool Exists(object obj) { return true_bool(ObjSys()->Exists(obj) != 0); }

    // Dromed.exe 0x004CB0B0
    virtual HRESULT SetName(object obj, const char *name) { return ObjSys()->NameObject(obj, name); }

    // Dromed.exe 0x004CB0D0: "" for an unnamed object.
    virtual cScrStr GetName(object obj)
    {
        const char *name = ObjSys()->GetName(obj);

        return cScrStr(name != NULL ? name : "");
    }

    // Dromed.exe 0x004CB100: 0 when no object has the name.
    virtual object Named(const char *name) { return object(ObjSys()->GetObjectNamed(name)); }

    // Dromed.exe 0x004CB160
    virtual HRESULT AddMetaProperty(object obj, object metaProp)
    {
        return TraitMan()->AddObjMetaProperty(obj, metaProp);
    }

    // Dromed.exe 0x004CB1A0
    virtual HRESULT RemoveMetaProperty(object obj, object metaProp)
    {
        return TraitMan()->RemoveObjMetaProperty(obj, metaProp);
    }

    // Dromed.exe 0x004CB1C0: the metaproperty is one of the object's own
    // donors.
    virtual true_bool HasMetaProperty(object obj, object metaProp)
    {
        return true_bool(TraitMan()->ObjHasDonorIntrinsically(obj, metaProp) != 0);
    }

    // Dromed.exe 0x004CB1F0: the archetype is anywhere among its donors.
    virtual true_bool InheritsFrom(object obj, object archetype)
    {
        return true_bool(TraitMan()->ObjHasDonor(obj, archetype) != 0);
    }

    // Dromed.exe 0x004CB140
    virtual true_bool IsTransient(object obj) { return true_bool(ObjSys()->ObjIsTransient(obj) != 0); }

    // Dromed.exe 0x004CB120
    virtual HRESULT SetTransience(object obj, true_bool transient)
    {
        return ObjSys()->SetObjTransience(obj, transient);
    }

    // Dromed.exe 0x004CB2F0: the location's vector.
    virtual cScrVec Position(object obj)
    {
        ::Position *pos = ObjPosGet(obj);

        if (pos == NULL)
            CriticalMsg("pos != NULL", kFile, 0x9C);
        return cScrVec(pos->loc.vec);
    }

    // Dromed.exe 0x004CB330: bank, pitch and heading in degrees
    // (angle * 180 / 32768, the float order of 1.37).
    virtual cScrVec Facing(object obj)
    {
        ::Position *pos = ObjPosGet(obj);

        if (pos == NULL)
            CriticalMsg("pos != NULL", kFile, 0xA3);
        return cScrVec((float)pos->fac.tx * 180.0f * (1.0f / 32768.0f), (float)pos->fac.ty * 180.0f * (1.0f / 32768.0f),
                       (float)pos->fac.tz * 180.0f * (1.0f / 32768.0f));
    }

    // Dromed.exe 0x004CB220 (not ported: object physics)
    virtual HRESULT Teleport(object, const cScrVec &, const cScrVec &, object)
    {
        SCRSRV_NOT_PORTED("Object.Teleport");
        return E_FAIL;
    }

    // Dromed.exe 0x004CB3E0 (not ported: the object set parser)
    virtual int AddMetaPropertyToMany(object, const cScrStr &)
    {
        SCRSRV_NOT_PORTED("Object.AddMetaPropertyToMany");
        return 0;
    }

    // Dromed.exe 0x004CB4C0 (not ported: the object set parser)
    virtual int RemoveMetaPropertyFromMany(object, const cScrStr &)
    {
        SCRSRV_NOT_PORTED("Object.RemoveMetaPropertyFromMany");
        return 0;
    }

    // Dromed.exe 0x004CB5A0 (not ported: g_aRendObjVisible)
    virtual true_bool RenderedThisFrame(object)
    {
        SCRSRV_NOT_PORTED("Object.RenderedThisFrame");
        return true_bool(FALSE);
    }
};

static cObjectSrv g_ObjectSrvScriptService;
static sScrSrvRegData g_ObjectSrvScrSrvRegData(&g_ObjectSrvScriptService, &IID_IObjectScriptService);
