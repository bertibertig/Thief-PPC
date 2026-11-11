// Thief PPC: src\object\propbool.h: the store of kPropertyImplBoolean, two
// bit sets over the object ID space (value and in use). 1.37's Get stores
// the value but always returns FALSE, and Delete always S_FALSE; the
// property layer above then falls back to the donor. Kept as it is.
#ifndef PROPBOOL_H
#define PROPBOOL_H

#include "proparry.h"

// Vtable 0x00672768: Create 0x004AEB50, Delete 0x004AEBB0, Get 0x004AEC40,
// Set 0x004AECA0, Copy 0x004AED50, Reset 0x004AEE30, IterStart
// 0x004AEE80, IterNext 0x004AEEA0.
class cBoolPropertyStore : public cPropertyStore<cSimpleDataOps> {
public:
    cBoolPropertyStore(ObjID min = gMinObjID, ObjID max = gMaxObjID)
        : m_Values(max - min), m_InUse(max - min), m_Min(min), m_Max(max)
    {
    }

    virtual const sPropertyStoreDesc *Describe()
    {
        static const sPropertyStoreDesc desc = { "Bit Vector" };
        return &desc;
    }

    virtual sDatum Create(ObjID obj)
    {
        if (InBounds(obj) && !InUse(obj))
            m_InUse.Set(obj - m_Min);
        return sDatum();
    }

    virtual HRESULT Delete(ObjID obj)
    {
        if (InBounds(obj) && InUse(obj)) {
            m_InUse.Clear(obj - m_Min);
            m_Values.Clear(obj - m_Min);
        }
        return S_FALSE;
    }

    virtual int Relevant(ObjID obj) { return InBounds(obj) && InUse(obj); }

    virtual int Get(ObjID obj, sDatum *value)
    {
        if (InBounds(obj) && InUse(obj))
            *value = sDatum(m_Values.IsSet(obj - m_Min));
        return FALSE;
    }

    virtual HRESULT Set(ObjID obj, sDatum value)
    {
        int wasInUse;

        if (!InBounds(obj))
            return E_FAIL;
        wasInUse = InUse(obj);
        m_InUse.Set(obj - m_Min);
        m_Values.Assign(obj - m_Min, value.value != NULL);
        return wasInUse ? S_FALSE : S_OK;
    }

    virtual sDatum Copy(ObjID to, ObjID from)
    {
        int value;

        if (!InBounds(to) || !InBounds(from) || !InUse(from))
            return sDatum();
        value = m_Values.IsSet(from - m_Min);
        m_Values.Assign(to - m_Min, value);
        m_InUse.Set(to - m_Min);
        return sDatum(value);
    }

    virtual HRESULT Reset()
    {
        m_InUse.ClearAll();
        m_Values.ClearAll();
        return S_OK;
    }

    virtual HRESULT IterStart(sPropertyObjIter *iter)
    {
        iter->next = m_Min;
        return S_OK;
    }

    virtual int IterNext(sPropertyObjIter *iter, ObjID *obj, sDatum *value)
    {
        while (iter->next < m_Max && !InUse(iter->next))
            ++iter->next;
        if (iter->next >= m_Max)
            return FALSE;
        if (obj != NULL)
            *obj = iter->next;
        if (value != NULL)
            *value = sDatum(m_Values.IsSet(iter->next - m_Min));
        ++iter->next;
        return TRUE;
    }

    virtual HRESULT IterStop(sPropertyObjIter *) { return S_OK; }

private:
    int InBounds(ObjID obj) const { return obj >= m_Min && obj < m_Max; }
    int InUse(ObjID obj) const { return m_InUse.IsSet(obj - m_Min); }

    cPackedBoolSet m_Values;   // +0x14
    cPackedBoolSet m_InUse;    // +0x1C
    ObjID m_Min, m_Max;        // +0x24, +0x28
};

#endif
