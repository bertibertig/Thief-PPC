// Thief PPC: src\object\propsto_.h: the base of the property stores: a
// reference count, the property's ID and the data ops (cPropertyStore
// layout: vtable +0, count +4, ID +8, ops +0xC).
#ifndef PROPSTO__H
#define PROPSTO__H

#include "propstor.h"
#include "dataops_.h"

// cUnknownPropertyStore/cBasePropertyStore: deletes itself on the last
// release.
class cBasePropertyStore : public IPropertyStore {
public:
    cBasePropertyStore() : m_nRefs(1), m_ID(PROPID_NULL) {}
    virtual ~cBasePropertyStore() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject)
    {
        if (IsEqualGUID(id, &IID_IPropertyStore) || IsEqualGUID(id, &IID_IUnknown)) {
            *ppObject = this;
            AddRef();
            return S_OK;
        }
        *ppObject = NULL;
        return E_NOINTERFACE;
    }
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release()
    {
        if (--m_nRefs != 0)
            return m_nRefs;
        delete this;
        return 0;
    }

    // Dromed.exe 0x004031D0
    virtual HRESULT SetID(PropertyID id)
    {
        m_ID = id;
        return S_OK;
    }

protected:
    ulong m_nRefs;    // +0x04
    PropertyID m_ID;  // +0x08
};

template <class OPS>
class cPropertyStore : public cBasePropertyStore {
public:
    // e.g. Dromed.exe 0x0041EA50
    virtual int GetCopy(ObjID obj, sDatum *value)
    {
        sDatum datum;

        if (!Get(obj, &datum))
            return FALSE;
        *value = m_Ops.New();
        m_Ops.Copy(value, datum);
        return TRUE;
    }
    // e.g. Dromed.exe 0x00444E20
    virtual HRESULT ReleaseCopy(ObjID, sDatum value) { return m_Ops.Delete(value); }
    // e.g. Dromed.exe 0x004A7B60
    virtual HRESULT WriteObj(ObjID obj, IDataOpsFile *file)
    {
        sDatum datum;

        if (Get(obj, &datum))
            return m_Ops.Write(datum, file);
        return S_FALSE;
    }
    // e.g. Dromed.exe 0x0040F870: 1.37 keeps the value when Read fails.
    virtual HRESULT ReadObj(ObjID obj, IDataOpsFile *file, int version)
    {
        sDatum datum = Create(obj);
        HRESULT result = m_Ops.Read(&datum, file, version);

        if (result >= 0)
            Set(obj, datum);
        return result;
    }
    // e.g. Dromed.exe 0x004A5050
    virtual int WriteVersion() { return m_Ops.Version(); }
    // e.g. Dromed.exe 0x00444E00
    virtual IDataOps *GetOps()
    {
        m_Ops.AddRef();
        return &m_Ops;
    }
    virtual HRESULT SetOps(IDataOps *) { return E_FAIL; }

protected:
    OPS m_Ops;        // +0x0C
};

// The generic stores take their ops from the property (SetOps).
template <class STORE>
class cGenericPropertyStore : public STORE {
public:
    // Dromed.exe 0x004F2AB0
    virtual HRESULT SetOps(IDataOps *ops)
    {
        this->m_Ops.SetOps(ops);
        return S_OK;
    }
};

#endif
