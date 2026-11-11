// Thief PPC: src\object\proparry.h: a store in an array over the object
// ID space (kPropertyImplBigArray), with a bit per object in use. 1.37
// sizes it once from gMinObjID..gMaxObjID; it does not follow a resize.
#ifndef PROPARRY_H
#define PROPARRY_H

#include "propsto_.h"
#include "osysbase.h"

// A bit set over [0, size) (cPackedBoolSet: 32-bit words, cleared).
class cPackedBoolSet {
public:
    explicit cPackedBoolSet(int size) : m_nSize(size)
    {
        m_pBits = new ulong[(size >> 5) + 1];
        ClearAll();
    }
    ~cPackedBoolSet() { delete[] m_pBits; }

    int IsSet(int index) const { return (m_pBits[index >> 5] >> (index & 31)) & 1; }
    void Set(int index) { m_pBits[index >> 5] |= 1UL << (index & 31); }
    void Clear(int index) { m_pBits[index >> 5] &= ~(1UL << (index & 31)); }
    void Assign(int index, int value)
    {
        m_pBits[index >> 5] = (m_pBits[index >> 5] & ~(1UL << (index & 31))) | ((ulong)(value != 0) << (index & 31));
    }
    void ClearAll() { memset(m_pBits, 0, ((m_nSize >> 5) + 1) * sizeof(ulong)); }

private:
    ulong *m_pBits;
    int m_nSize;

    cPackedBoolSet(const cPackedBoolSet &);
    cPackedBoolSet &operator=(const cPackedBoolSet &);
};

// cArrayPropertyStore<cDelegatingDataOps>: constructor 0x004F4600, Delete
// 0x004F46D0, Set 0x004F4760, Reset 0x004F4800 (the others are shared
// with cArrayPropertyStore<cPosOps>, e.g. Create 0x00428400).
template <class OPS>
class cArrayPropertyStore : public cPropertyStore<OPS> {
public:
    cArrayPropertyStore(ObjID min = gMinObjID, ObjID max = gMaxObjID)
        : m_InUse(max - min), m_Min(min), m_Max(max)
    {
        m_pValues = new sDatum[max - min];
    }
    ~cArrayPropertyStore() { delete[] m_pValues; }

    virtual const sPropertyStoreDesc *Describe()
    {
        static const sPropertyStoreDesc desc = { "Array" };
        return &desc;
    }

    virtual sDatum Create(ObjID obj)
    {
        sDatum value;

        if (InBounds(obj) && !InUse(obj)) {
            value = this->m_Ops.New();
            Slot(obj) = value;
            m_InUse.Set(obj - m_Min);
        }
        return value;
    }

    virtual HRESULT Delete(ObjID obj)
    {
        if (!InBounds(obj) || !InUse(obj))
            return S_FALSE;
        this->m_Ops.Delete(Slot(obj));
        Slot(obj) = sDatum();
        m_InUse.Clear(obj - m_Min);
        return S_OK;
    }

    virtual int Relevant(ObjID obj) { return InBounds(obj) && InUse(obj); }

    virtual int Get(ObjID obj, sDatum *value)
    {
        if (!InBounds(obj) || !InUse(obj))
            return FALSE;
        *value = Slot(obj);
        return TRUE;
    }

    virtual HRESULT Set(ObjID obj, sDatum value)
    {
        if (!InBounds(obj))
            return E_FAIL;
        if (InUse(obj)) {
            this->m_Ops.Copy(&Slot(obj), value);
            return S_FALSE;
        }
        Slot(obj) = this->m_Ops.CopyNew(value);
        m_InUse.Set(obj - m_Min);
        return S_OK;
    }

    virtual sDatum Copy(ObjID to, ObjID from)
    {
        sDatum value;

        if (!InBounds(to) || !InBounds(from) || !InUse(from))
            return sDatum();
        value = Slot(from);
        if (InUse(to)) {
            this->m_Ops.Copy(&Slot(to), value);
        } else {
            Slot(to) = this->m_Ops.CopyNew(value);
            m_InUse.Set(to - m_Min);
        }
        return value;
    }

    virtual HRESULT Reset()
    {
        ObjID obj;

        for (obj = m_Min; obj < m_Max; ++obj) {
            if (InUse(obj)) {
                this->m_Ops.Delete(Slot(obj));
                Slot(obj) = sDatum();
                m_InUse.Clear(obj - m_Min);
            }
        }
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
            *value = Slot(iter->next);
        ++iter->next;
        return TRUE;
    }

    virtual HRESULT IterStop(sPropertyObjIter *) { return S_OK; }

protected:
    int InBounds(ObjID obj) const { return obj >= m_Min && obj < m_Max; }
    int InUse(ObjID obj) const { return m_InUse.IsSet(obj - m_Min); }
    sDatum &Slot(ObjID obj) const { return m_pValues[obj - m_Min]; }

    sDatum *m_pValues;         // +0x18 (biased by -min in 1.37)
    cPackedBoolSet m_InUse;    // +0x1C
    ObjID m_Min, m_Max;        // +0x24, +0x28
};

#endif
