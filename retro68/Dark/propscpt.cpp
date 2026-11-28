// Thief PPC: src\script\propscpt.cpp (Dromed.exe module propscpt.obj):
// the property script service (propscpt.h), a static service registered
// with the script manager. The property manager comes from the aggregate
// on the first call and is kept (+0x08 of the service in 1.37).
//
// Reconstructed: Add, Remove, CopyFrom and Possessed (a property's
// Create, Delete, Copy and IsRelevant by its name). Not ported yet
// (logged no-ops, no reconstructed script calls them): Get and both Sets,
// which convert between a multiparm and the property's value or field
// through its structure description (IStructDescTools, sdesc: Lookup by
// the type name, GetParmFromField / SetFieldFromParm, the string
// property's text form).
//
// Port deviation: 1.37 never releases the property GetPropertyNamed
// handed these methods (a reference leak); the port does.

#include "propscpt.h"

#include "appagg.h"
#include "propman.h"
#include "property.h"

// LG's interface ID (0x006853B0 in 1.37).
DEFINE_LG_GUID(IID_IPropertyScriptService, 0xDA);

class cPropertySrv : public cScriptServiceImplBase<IPropertyScriptService, &IID_IPropertyScriptService> {
public:
    cPropertySrv() : m_pPropMan(NULL) {}

    // Dromed.exe 0x004CB770 (not ported: sdesc)
    virtual cMultiParm Get(object, const char *, const char *)
    {
        SCRSRV_NOT_PORTED("Property.Get");
        return cMultiParm(0);
    }

    // Dromed.exe 0x004CBD40 (not ported: sdesc)
    virtual HRESULT Set(object, const char *, const char *, const cMultiParm &)
    {
        SCRSRV_NOT_PORTED("Property.Set (field)");
        return E_FAIL;
    }

    // Dromed.exe 0x004CBD10 (not ported: sdesc; 1.37 calls the field Set
    // with no field)
    virtual HRESULT Set(object, const char *, const cMultiParm &)
    {
        SCRSRV_NOT_PORTED("Property.Set");
        return E_FAIL;
    }

    // Dromed.exe 0x004CC110: S_FALSE for object 0, E_FAIL (0x80004005)
    // for an unknown property, else S_OK (the property's result is
    // dropped).
    virtual HRESULT Add(object obj, const char *pszProp)
    {
        IProperty *prop;
        HRESULT result = S_OK;

        if ((ObjID)obj == 0)
            return S_FALSE;
        prop = PropMan()->GetPropertyNamed(pszProp);
        if (prop->GetID() == -1)
            result = E_FAIL;
        else
            prop->Create(obj);
        SafeRelease(prop);
        return result;
    }

    // Dromed.exe 0x004CC170: as Add.
    virtual HRESULT Remove(object obj, const char *pszProp)
    {
        IProperty *prop;
        HRESULT result = S_OK;

        if ((ObjID)obj == 0)
            return S_FALSE;
        prop = PropMan()->GetPropertyNamed(pszProp);
        if (prop->GetID() == -1)
            result = E_FAIL;
        else
            prop->Delete(obj);
        SafeRelease(prop);
        return result;
    }

    // Dromed.exe 0x004CC230: S_FALSE when either object is 0, else as Add.
    virtual HRESULT CopyFrom(object targ, const char *pszProp, object src)
    {
        IProperty *prop;
        HRESULT result = S_OK;

        if ((ObjID)targ == 0 || (ObjID)src == 0)
            return S_FALSE;
        prop = PropMan()->GetPropertyNamed(pszProp);
        if (prop->GetID() == -1)
            result = E_FAIL;
        else
            prop->Copy(targ, src);
        SafeRelease(prop);
        return result;
    }

    // Dromed.exe 0x004CC1D0: the object has it, itself or by a donor;
    // FALSE for object 0 or an unknown property.
    virtual BOOL Possessed(object obj, const char *pszProp)
    {
        IProperty *prop;
        BOOL result = FALSE;

        if ((ObjID)obj == 0)
            return FALSE;
        prop = PropMan()->GetPropertyNamed(pszProp);
        if (prop->GetID() != -1)
            result = prop->IsRelevant(obj);
        SafeRelease(prop);
        return result;
    }

private:
    IPropertyManager *PropMan()
    {
        if (m_pPropMan == NULL)
            m_pPropMan = AppGetObj(IPropertyManager);
        return m_pPropMan;
    }

    IPropertyManager *m_pPropMan; // +0x08
};

static cPropertySrv g_PropertySrvScriptService;
static sScrSrvRegData g_PropertySrvScrSrvRegData(&g_PropertySrvScriptService, &IID_IPropertyScriptService);
