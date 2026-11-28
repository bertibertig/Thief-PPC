// Thief PPC: src\script\propscpt.cpp (Dromed.exe module propscpt.obj):
// the property script service (propscpt.h), a static service registered
// with the script manager. The property manager comes from the aggregate
// on the first call and is kept (+0x08 of the service in 1.37).
//
// Reconstructed: Get and both Sets (a field of the value, found by name
// in the structure description registered under the property's type
// name, IStructDescTools::Lookup, converted by GetParmFromField /
// SetFieldFromParm; a property without a description as a string
// property, whole), Add, Remove, CopyFrom and Possessed (a property's
// Create, Delete, Copy and IsRelevant by its name). The tools come from
// the aggregate on first use (+0x0C).
//
// Port deviations: 1.37 never releases the property GetPropertyNamed
// handed these methods (a reference leak), nor the store and ops on two
// early returns; the port does. A string property without a value reads
// as "" (1.37 makes a multiparm of the NULL).

#include "propscpt.h"

#include "appagg.h"
#include "propface.h"
#include "propman.h"
#include "property.h"
#include "propstor.h"
#include "sdesparm.h"
#include "sdestool.h"
#include "trait.h"

// LG's interface ID (0x006853B0 in 1.37).
DEFINE_LG_GUID(IID_IPropertyScriptService, 0xDA);

static const char kFile[] = "r:\\prj\\campatch\\skup\\campatch\\src\\propscpt.cpp";

class cPropertySrv : public cScriptServiceImplBase<IPropertyScriptService, &IID_IPropertyScriptService> {
public:
    cPropertySrv() : m_pPropMan(NULL), m_pSdescTools(NULL) {}

    // Dromed.exe 0x004CB770: int 0 for object 0, an unknown property or
    // an unknown field. A property with a description: the named field,
    // the only one when pszField is NULL (a CriticalMsg if there are
    // more). Without one: a string property's value when pszField is NULL.
    virtual cMultiParm Get(object sobj, const char *pszProp, const char *pszField)
    {
        ObjID obj = sobj;
        IProperty *prop;
        const sStructDesc *sdesc;
        IStringProperty *strProp;
        const char *str;
        cMultiParm result(0);
        int i;

        if (obj == 0)
            return result;
        prop = PropMan()->GetPropertyNamed(pszProp);
        if (prop->GetID() == -1) {
            SafeRelease(prop);
            return result;
        }
        sdesc = SdescTools()->Lookup(prop->DescribeType()->type);
        if (sdesc == NULL) {
            if (pszField == NULL && prop->QueryInterface(&IID_IStringProperty, (void **)&strProp) >= 0) {
                str = NULL;
                strProp->Get(obj, &str);
                result = str != NULL ? str : "";
                strProp->Release();
            }
        } else if (pszField == NULL) {
            if (sdesc->nfields != 1)
                CriticalMsg(LogFmt("Property %s has multiple fields", pszProp), kFile, 0xB5);
            result = GetPropField(prop, obj, &sdesc->fields[0]);
        } else {
            for (i = 0; i < sdesc->nfields; ++i) {
                if (strcasecmp(sdesc->fields[i].name, pszField) == 0) {
                    result = GetPropField(prop, obj, &sdesc->fields[i]);
                    break;
                }
            }
        }
        SafeRelease(prop);
        return result;
    }

    // Dromed.exe 0x004CBD40: S_FALSE for object 0, else S_OK whatever
    // happened. The named field (the only one for NULL), the property made
    // if the object has none; without a description a string property's
    // value (the parm as text) when pszField is NULL.
    virtual HRESULT Set(object sobj, const char *pszProp, const char *pszField, const cMultiParm &value)
    {
        ObjID obj = sobj;
        IProperty *prop;
        const sStructDesc *sdesc;
        IStringProperty *strProp;
        int i;

        if (obj == 0)
            return S_FALSE;
        prop = PropMan()->GetPropertyNamed(pszProp);
        if (prop->GetID() == -1) {
            SafeRelease(prop);
            return S_OK;
        }
        sdesc = SdescTools()->Lookup(prop->DescribeType()->type);
        if (sdesc == NULL) {
            if (pszField == NULL && prop->QueryInterface(&IID_IStringProperty, (void **)&strProp) >= 0) {
                strProp->Set(obj, (const char *)value);
                strProp->Release();
            }
        } else if (pszField == NULL) {
            if (sdesc->nfields != 1)
                CriticalMsg(LogFmt("Property %s has multiple fields", pszProp), kFile, 0x13B);
            SetPropField(prop, obj, &sdesc->fields[0], value);
        } else {
            for (i = 0; i < sdesc->nfields; ++i) {
                if (strcasecmp(sdesc->fields[i].name, pszField) == 0) {
                    SetPropField(prop, obj, &sdesc->fields[i], value);
                    break;
                }
            }
        }
        SafeRelease(prop);
        return S_OK;
    }

    // Dromed.exe 0x004CBD10: the field Set without a field.
    virtual HRESULT Set(object obj, const char *pszProp, const cMultiParm &value)
    {
        Set(obj, pszProp, NULL, value);
        return S_OK;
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

    IStructDescTools *SdescTools()
    {
        if (m_pSdescTools == NULL)
            m_pSdescTools = AppGetObj(IStructDescTools);
        return m_pSdescTools;
    }

    // (inlined in 1.37) The object itself when it has the property, else
    // its donor's (OBJ_NULL when none).
    static ObjID GetPropDonor(IProperty *prop, ObjID obj)
    {
        ITrait *trait;
        ObjID donor;

        if (prop->IsSimplyRelevant(obj))
            return obj;
        if (prop->QueryInterface(&IID_ITrait, (void **)&trait) < 0)
            return 0;
        donor = trait->GetDonor(obj);
        trait->Release();
        return donor;
    }

    // (inlined in 1.37) The field of the object's (or its donor's) value
    // through a copy from the store; a pointer value (ops' BlockSize >= 0)
    // is the structure, else the datum itself is.
    static cMultiParm GetPropField(IProperty *prop, ObjID obj, const sFieldDesc *field)
    {
        IPropertyStore *store;
        IDataOps *ops;
        ObjID donor;
        sDatum dat;
        cMultiParm result(0);

        if (prop->QueryInterface(&IID_IPropertyStore, (void **)&store) < 0)
            return result;
        ops = store->GetOps();
        if (ops != NULL) {
            donor = GetPropDonor(prop, obj);
            if (donor != 0 && store->GetCopy(donor, &dat)) {
                if (ops->BlockSize(dat) >= 0)
                    result = GetParmFromField(field, dat.value);
                else
                    result = GetParmFromField(field, &dat);
                store->ReleaseCopy(obj, dat);
            }
            ops->Release();
        }
        store->Release();
        return result;
    }

    // (inlined in 1.37) The field into a copy of the object's own value
    // (made first if it has none), stored back and touched.
    static void SetPropField(IProperty *prop, ObjID obj, const sFieldDesc *field, const cMultiParm &value)
    {
        IPropertyStore *store;
        IDataOps *ops;
        sDatum dat;

        if (prop->QueryInterface(&IID_IPropertyStore, (void **)&store) < 0)
            return;
        ops = store->GetOps();
        if (ops != NULL) {
            if (store->GetCopy(obj, &dat) || (prop->Create(obj), store->GetCopy(obj, &dat))) {
                SetFieldFromParm(field, ops->BlockSize(dat) >= 0 ? dat.value : &dat, value);
                store->Set(obj, dat);
                prop->Touch(obj);
                store->ReleaseCopy(obj, dat);
            }
            ops->Release();
        }
        store->Release();
    }

    IPropertyManager *m_pPropMan;     // +0x08
    IStructDescTools *m_pSdescTools;  // +0x0C
};

static cPropertySrv g_PropertySrvScriptService;
static sScrSrvRegData g_PropertySrvScrSrvRegData(&g_PropertySrvScriptService, &IID_IPropertyScriptService);
