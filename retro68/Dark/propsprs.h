// Thief PPC: src\object\propsprs.h: a store in the hash table all sparse
// properties share, keyed by (object, property ID) (kPropertyImplSparseHash;
// the table is made by the property manager's Init with 10 slots). A
// walk goes over the whole table and skips the other properties' entries.
#ifndef PROPSPRS_H
#define PROPSPRS_H

#include "propsto_.h"
#include "hashpp.h"
#include "hashfns.h"

struct sObjPropPair {
    ObjID obj;
    PropertyID prop;

    sObjPropPair(ObjID o = OBJ_NULL, PropertyID p = PROPID_NULL) : obj(o), prop(p) {}
};

// HashThing over the 8 bytes of the pair as the x86 has them in memory.
struct sObjPropHashFuncs {
    static uint Hash(const sObjPropPair &pair)
    {
        uchar bytes[8];

        bytes[0] = (uchar)pair.obj;
        bytes[1] = (uchar)(pair.obj >> 8);
        bytes[2] = (uchar)(pair.obj >> 16);
        bytes[3] = (uchar)(pair.obj >> 24);
        bytes[4] = (uchar)pair.prop;
        bytes[5] = (uchar)(pair.prop >> 8);
        bytes[6] = (uchar)(pair.prop >> 16);
        bytes[7] = (uchar)(pair.prop >> 24);
        return HashThing(bytes, sizeof(bytes));
    }
    static BOOL IsEqual(const sObjPropPair &a, const sObjPropPair &b)
    {
        return a.obj == b.obj && a.prop == b.prop;
    }
};

class cObjPropDatumHashTable : public cHashTable<sObjPropPair, sDatum, sObjPropHashFuncs> {
public:
    explicit cObjPropDatumHashTable(int size) : cHashTable<sObjPropPair, sDatum, sObjPropHashFuncs>(size) {}

    // Dromed.exe 0x004F2C20: sPropertyDatabases::DB.
    static cObjPropDatumHashTable &DefaultTable() { return *DB; }

    static cObjPropDatumHashTable *DB; // Dromed.exe 0x007DCC70
};

// cSparseHashPropertyStore<cDelegatingDataOps>: Create 0x004F3840, Delete
// 0x004F3AD0, Relevant 0x004F3C90, Get 0x004F3D60, Set 0x004F3E70, Copy
// 0x004F4130, Reset 0x004F42E0, IterStart 0x004F4470, IterNext 0x004F44B0.
template <class OPS>
class cSparseHashPropertyStore : public cPropertyStore<OPS> {
public:
    typedef cObjPropDatumHashTable cTable;

    cSparseHashPropertyStore(cTable *table = NULL) : m_Table(table != NULL ? *table : cTable::DefaultTable()) {}

    virtual const sPropertyStoreDesc *Describe()
    {
        static const sPropertyStoreDesc desc = { "Sparse Hash Table" };
        return &desc;
    }

    virtual sDatum Create(ObjID obj)
    {
        sObjPropPair key = Key(obj);
        sDatum value;

        if (!m_Table.Lookup(key, &value)) {
            value = this->m_Ops.New();
            m_Table.Set(key, value);
        }
        return value;
    }

    virtual HRESULT Delete(ObjID obj)
    {
        sObjPropPair key = Key(obj);
        sDatum value;

        if (!m_Table.Lookup(key, &value))
            return S_FALSE;
        this->m_Ops.Delete(value);
        m_Table.Delete(key);
        return S_OK;
    }

    virtual int Relevant(ObjID obj) { return m_Table.HasKey(Key(obj)); }

    virtual int Get(ObjID obj, sDatum *value) { return m_Table.Lookup(Key(obj), value); }

    virtual HRESULT Set(ObjID obj, sDatum value)
    {
        sObjPropPair key = Key(obj);
        HRESULT result = S_OK;
        sDatum stored;

        if (m_Table.Lookup(key, &stored)) {
            this->m_Ops.Copy(&stored, value);
            result = S_FALSE;
        } else {
            stored = this->m_Ops.CopyNew(value);
        }
        m_Table.Set(key, stored);
        return result;
    }

    virtual sDatum Copy(ObjID to, ObjID from)
    {
        sDatum value;

        if (!m_Table.Lookup(Key(from), &value))
            return sDatum();
        m_Table.Set(Key(to), this->m_Ops.CopyNew(value));
        return value;
    }

    virtual HRESULT Reset()
    {
        int handle;

        for (handle = m_Table.IterFirst(); handle >= 0; handle = m_Table.IterNext(handle)) {
            if (m_Table.IterKey(handle).prop == this->m_ID) {
                this->m_Ops.Delete(m_Table.IterValue(handle));
                m_Table.Delete(m_Table.IterKey(handle));
            }
        }
        return S_OK;
    }

    virtual HRESULT IterStart(sPropertyObjIter *iter)
    {
        iter->state[0] = (void *)(long)m_Table.IterFirst();
        return S_OK;
    }

    virtual int IterNext(sPropertyObjIter *iter, ObjID *obj, sDatum *value)
    {
        int handle = (int)(long)iter->state[0];

        while (handle >= 0 && m_Table.IterKey(handle).prop != this->m_ID)
            handle = m_Table.IterNext(handle);
        if (handle < 0) {
            iter->state[0] = (void *)-1L;
            return FALSE;
        }
        if (obj != NULL)
            *obj = m_Table.IterKey(handle).obj;
        if (value != NULL)
            *value = m_Table.IterValue(handle);
        iter->state[0] = (void *)(long)m_Table.IterNext(handle);
        return TRUE;
    }

    virtual HRESULT IterStop(sPropertyObjIter *) { return S_OK; }

protected:
    sObjPropPair Key(ObjID obj) const { return sObjPropPair(obj, this->m_ID); }

    cTable &m_Table;  // +0x18
};

#endif
