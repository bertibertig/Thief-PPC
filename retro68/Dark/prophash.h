// Thief PPC: src\object\prophash.h: a store in a hash table of its own
// (cHashTable<ObjID, sDatum, cHashFunctions>, from 3 slots; the generic
// one is kPropertyImplHash). Saved in the table's slot order.
#ifndef PROPHASH_H
#define PROPHASH_H

#include "propsto_.h"
#include "hashpp.h"

enum { kPropHashDefaultSize = 3 };

typedef cHashTable<ObjID, sDatum, cHashTableFunctions<ObjID> > cPropertyHashTable;

// cHashPropertyStore<cDelegatingDataOps>: Create 0x004F2C40, Delete
// 0x004F2E90, Relevant 0x004F3010, Get 0x004F30B0, Set 0x004F3190, Copy
// 0x004F33F0, Reset 0x004F35D0, IterStart 0x004F3740, IterNext 0x004F3780.
template <class OPS>
class cHashPropertyStore : public cPropertyStore<OPS> {
public:
    cHashPropertyStore() : m_Table(kPropHashDefaultSize) {}
    ~cHashPropertyStore() {}

    virtual const sPropertyStoreDesc *Describe()
    {
        static const sPropertyStoreDesc desc = { "Hash Table" };
        return &desc;
    }

    virtual sDatum Create(ObjID obj)
    {
        sDatum value;

        if (obj == OBJ_NULL)
            CriticalMsg("obj != OBJ_NULL", "r:\\prj\\campatch\\skup\\campatch\\src\\prophash.h", 0x36);
        if (!m_Table.Lookup(obj, &value)) {
            value = this->m_Ops.New();
            m_Table.Set(obj, value);
        }
        return value;
    }

    virtual HRESULT Delete(ObjID obj)
    {
        sDatum value;

        if (!m_Table.Lookup(obj, &value))
            return S_FALSE;
        this->m_Ops.Delete(value);
        m_Table.Delete(obj);
        return S_OK;
    }

    virtual int Relevant(ObjID obj) { return m_Table.HasKey(obj); }

    virtual int Get(ObjID obj, sDatum *value) { return m_Table.Lookup(obj, value); }

    virtual HRESULT Set(ObjID obj, sDatum value)
    {
        HRESULT result = S_OK;
        sDatum stored;

        if (m_Table.Lookup(obj, &stored)) {
            this->m_Ops.Copy(&stored, value);
            result = S_FALSE;
        } else {
            stored = this->m_Ops.CopyNew(value);
        }
        m_Table.Set(obj, stored);
        return result;
    }

    // A value to already had is overwritten, not freed (as in 1.37).
    virtual sDatum Copy(ObjID to, ObjID from)
    {
        sDatum value;

        if (!m_Table.Lookup(from, &value))
            return sDatum();
        m_Table.Set(to, this->m_Ops.CopyNew(value));
        return value;
    }

    virtual HRESULT Reset()
    {
        int handle;

        for (handle = m_Table.IterFirst(); handle >= 0; handle = m_Table.IterNext(handle))
            this->m_Ops.Delete(m_Table.IterValue(handle));
        m_Table.Clear(kPropHashDefaultSize);
        return S_OK;
    }

    // The iterator keeps the slot index in state[0] (-1: done).
    virtual HRESULT IterStart(sPropertyObjIter *iter)
    {
        iter->state[0] = (void *)(long)m_Table.IterFirst();
        return S_OK;
    }

    virtual int IterNext(sPropertyObjIter *iter, ObjID *obj, sDatum *value)
    {
        int handle = (int)(long)iter->state[0];

        if (handle < 0)
            return FALSE;
        if (obj != NULL)
            *obj = m_Table.IterKey(handle);
        if (value != NULL)
            *value = m_Table.IterValue(handle);
        iter->state[0] = (void *)(long)m_Table.IterNext(handle);
        return TRUE;
    }

    virtual HRESULT IterStop(sPropertyObjIter *) { return S_OK; }

protected:
    cPropertyHashTable m_Table;   // +0x18
};

#endif
