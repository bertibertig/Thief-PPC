// Thief PPC: x:\prj\tech\h\hashpp.h and hshpptem.h, the open-addressing
// hash table of the tech libraries for scalar keys (cHashTable<KEY,
// VALUE, cScalarHashFunctions<KEY>>). Each slot has a state byte (empty,
// deleted, full). The table starts at the first prime from 10 and is
// rebuilt when full plus deleted slots pass 80 % (bigger by a quarter of
// the full count unless deleted slots dominate).
//
// The original probes with a key-dependent power-of-two step
// (Dromed.exe 0x004293E0 and the inline Insert in LoadObjMappingTable);
// the port probes linearly. Nothing iterates the tables that use this
// (objremap), so only Insert/Set/Lookup/Delete are observable.
#ifndef HASHPP_H
#define HASHPP_H

#include "lg.h"

template <class KEY, class VALUE>
class cHashTable {
public:
    cHashTable() : m_nFull(0), m_nDeleted(0)
    {
        m_nSize = 10;
        while (!IsPrime(m_nSize))
            ++m_nSize;
        Allocate();
    }
    ~cHashTable()
    {
        free(m_pStates);
        free(m_pEntries);
    }

    // Adds key without looking for it first; FALSE when the table is full.
    short Insert(const KEY &key, const VALUE &value)
    {
        int index;

        if ((m_nFull + m_nDeleted) * 100 > m_nSize * 80)
            Grow(m_nDeleted >= m_nFull ? m_nSize : m_nSize + m_nFull * 100 / 80);
        index = FindSlot(key);
        if (index < 0)
            return FALSE;
        if (m_pStates[index] == kDeleted)
            --m_nDeleted;
        m_pStates[index] = kFull;
        m_pEntries[index].key = key;
        m_pEntries[index].value = value;
        ++m_nFull;
        return TRUE;
    }

    // Replaces the value of key, or adds it.
    short Set(const KEY &key, const VALUE &value)
    {
        int index = Find(key);

        if (index < 0)
            return Insert(key, value);
        m_pEntries[index].value = value;
        return TRUE;
    }

    short Lookup(const KEY &key, VALUE *value) const
    {
        int index = Find(key);

        if (index < 0)
            return FALSE;
        *value = m_pEntries[index].value;
        return TRUE;
    }

    short Delete(const KEY &key)
    {
        int index = Find(key);

        if (index < 0)
            return FALSE;
        m_pStates[index] = kDeleted;
        --m_nFull;
        ++m_nDeleted;
        return TRUE;
    }

    int nElems() const { return m_nFull; }

private:
    enum { kEmpty = 0, kDeleted = 1, kFull = 2 };
    struct sEntry {
        KEY key;
        VALUE value;
    };

    static int IsPrime(int value)
    {
        int i;

        if (value < 2)
            return FALSE;
        for (i = 2; i * i <= value; ++i) {
            if (value % i == 0)
                return FALSE;
        }
        return TRUE;
    }

    uint Home(const KEY &key) const { return (uint)key % (uint)m_nSize; }

    void Allocate()
    {
        m_pStates = (uchar *)malloc(m_nSize);
        memset(m_pStates, kEmpty, m_nSize);
        m_pEntries = (sEntry *)malloc(m_nSize * sizeof(sEntry));
    }

    // A slot that is not full on key's probe path, or -1.
    int FindSlot(const KEY &key) const
    {
        int index = Home(key), i;

        for (i = 0; i < m_nSize; ++i, index = (index + 1) % m_nSize) {
            if (m_pStates[index] != kFull)
                return index;
        }
        return -1;
    }

    // The full slot holding key, or -1.
    int Find(const KEY &key) const
    {
        int index = Home(key), i;

        for (i = 0; i < m_nSize; ++i, index = (index + 1) % m_nSize) {
            if (m_pStates[index] == kEmpty)
                return -1;
            if (m_pStates[index] == kFull && m_pEntries[index].key == key)
                return index;
        }
        return -1;
    }

    void Grow(int size)
    {
        uchar *states = m_pStates;
        sEntry *entries = m_pEntries;
        int oldSize = m_nSize, i;

        while (!IsPrime(size))
            ++size;
        m_nSize = size;
        m_nFull = 0;
        m_nDeleted = 0;
        Allocate();
        for (i = 0; i < oldSize; ++i) {
            if (states[i] == kFull)
                Insert(entries[i].key, entries[i].value);
        }
        free(states);
        free(entries);
    }

    int m_nSize;
    int m_nFull;
    int m_nDeleted;
    uchar *m_pStates;
    sEntry *m_pEntries;

    cHashTable(const cHashTable &);
    cHashTable &operator=(const cHashTable &);
};

#endif
