// Thief PPC: x:\prj\tech\h\hashpp.h and hshpptem.h, the open-addressing
// hash table of the tech libraries, cHashTable<KEY, VALUE, FUNCS>.
//
// Layout of the original (vtable +0): size +4, log2(size) +8, full slots
// +0xC, deleted slots +0x10, state bytes +0x14 (empty 0, deleted 1,
// full 2), entries {key, value} +0x18. The size is always prime. A key
// starts at Hash(key) % size and steps by 1 << (Hash(key) % log2(size)),
// wrapping. Before an insert the table is rebuilt when full plus deleted
// slots pass 80 %: at the same size when deleted slots dominate, else
// bigger by full * 100 / 80. Iteration walks the full slots in index
// order, which is the order the property stores save in.
//
// Instances: cHashTable<int,int,cHashTableFunctions<int>> 0x0042A110
// (ctor), Init 0x0042A0C0, Insert 0x00429110 (cScalarHashFunctions),
// Grow 0x004293E0, find_elem 0x0040F2C0.
#ifndef HASHPP_H
#define HASHPP_H

#include "lg.h"
#include "hashfns.h"

#include <string.h>

// Dromed.exe 0x005D7A70
inline int HashLog2(int x)
{
    if (x < 2)
        return 0;
    return 1 + HashLog2(x / 2);
}

// Dromed.exe 0x005D7A90. Trial division by odd numbers up to the square
// root; 1.37 calls 2 not prime (sizes start well above it).
inline BOOL HashIsPrime(uint n)
{
    uint i, root;

    if (n < 3 || (n & 1) == 0)
        return FALSE;
    root = 1;
    while ((root + 1) * (root + 1) <= n)
        ++root;
    for (i = 3; i <= root; i += 2) {
        if (n % i == 0)
            return FALSE;
    }
    return TRUE;
}

// The key itself is the hash (objremap's cScalarHashFunctions<int>).
template <class KEY>
struct cScalarHashFunctions {
    static uint Hash(const KEY &key) { return (uint)key; }
    static BOOL IsEqual(const KEY &a, const KEY &b) { return a == b; }
};

// Scalars through the Pearson pair of hashfns.cpp.
template <class KEY>
struct cHashTableFunctions {
    static uint Hash(const KEY &key) { return HashPtr((const void *)(long)key); }
    static BOOL IsEqual(const KEY &a, const KEY &b) { return a == b; }
};

struct cStringHashFunctions {
    static uint Hash(const char *key) { return HashString(key); }
    static BOOL IsEqual(const char *a, const char *b) { return strcmp(a, b) == 0; }
};

struct cCaselessStringHashFunctions {
    static uint Hash(const char *key) { return HashStringCaseless(key); }
    static BOOL IsEqual(const char *a, const char *b) { return strcasecmp(a, b) == 0; }
};

enum { kHashDefaultSize = 10 };

template <class KEY, class VALUE, class FUNCS = cScalarHashFunctions<KEY> >
class cHashTable {
public:
    struct sEntry {
        KEY key;
        VALUE value;
    };

    explicit cHashTable(int size = kHashDefaultSize) : m_nFull(0), m_nDeleted(0)
    {
        while (!HashIsPrime(size))
            ++size;
        m_nSize = size;
        Init();
    }
    virtual ~cHashTable()
    {
        delete[] m_pStates;
        delete[] m_pEntries;
    }

    // Adds key without looking for it first.
    BOOL Insert(const KEY &key, const VALUE &value)
    {
        int index;

        if ((m_nFull + m_nDeleted) * 100 > m_nSize * 80)
            Grow(m_nDeleted < m_nFull ? m_nSize + m_nFull * 100 / 80 : m_nSize);
        index = FindIndex(key);
        if (index < 0)
            return FALSE;
        m_pEntries[index].key = key;
        m_pEntries[index].value = value;
        if (m_pStates[index] == kDeleted)
            --m_nDeleted;
        m_pStates[index] = kFull;
        ++m_nFull;
        return TRUE;
    }

    // Replaces the value of key, or adds it.
    BOOL Set(const KEY &key, const VALUE &value)
    {
        int index;

        if (FindElem(key, &index)) {
            m_pEntries[index].value = value;
            return TRUE;
        }
        return Insert(key, value);
    }

    BOOL Lookup(const KEY &key, VALUE *value) const
    {
        int index;

        if (!FindElem(key, &index))
            return FALSE;
        *value = m_pEntries[index].value;
        return TRUE;
    }

    // The value of key, or a zero VALUE.
    VALUE Search(const KEY &key) const
    {
        int index;

        if (!FindElem(key, &index))
            return VALUE();
        return m_pEntries[index].value;
    }

    BOOL HasKey(const KEY &key) const
    {
        int index;
        return FindElem(key, &index);
    }

    BOOL Delete(const KEY &key)
    {
        int index;

        if (!FindElem(key, &index))
            return FALSE;
        m_pStates[index] = kDeleted;
        --m_nFull;
        ++m_nDeleted;
        return TRUE;
    }

    // Empties the table, at a new size when one is given.
    void Clear(int size = 0)
    {
        delete[] m_pStates;
        delete[] m_pEntries;
        if (size > 0) {
            while (!HashIsPrime(size))
                ++size;
            m_nSize = size;
        }
        m_nFull = 0;
        m_nDeleted = 0;
        Init();
    }

    int nElems() const { return m_nFull; }

    // Iteration over the full slots in index order: a handle is the
    // slot index, -1 when done.
    int IterFirst() const { return IterNextFrom(0); }
    int IterNext(int handle) const { return IterNextFrom(handle + 1); }
    const KEY &IterKey(int handle) const { return m_pEntries[handle].key; }
    VALUE &IterValue(int handle) const { return m_pEntries[handle].value; }

private:
    enum { kEmpty = 0, kDeleted = 1, kFull = 2 };

    void Init()
    {
        m_nLog2 = HashLog2(m_nSize);
        m_pStates = new uchar[m_nSize];
        memset(m_pStates, kEmpty, m_nSize);
        m_pEntries = new sEntry[m_nSize];
    }

    int Step(uint hash, int index, int &delta) const
    {
        if (delta == 0)
            delta = 1 << (hash % (uint)m_nLog2);
        index += delta;
        while (index >= m_nSize)
            index -= m_nSize;
        return index;
    }

    // The first slot that is not full on key's probe path, or -1.
    int FindIndex(const KEY &key) const
    {
        uint hash = FUNCS::Hash(key);
        int index = hash % (uint)m_nSize, delta = 0, i;

        for (i = 0; i < m_nSize; ++i) {
            if (m_pStates[index] != kFull)
                return index;
            index = Step(hash, index, delta);
        }
        return -1;
    }

    // The full slot holding key; the probe stops at an empty slot.
    BOOL FindElem(const KEY &key, int *index) const
    {
        uint hash = FUNCS::Hash(key);
        int i = hash % (uint)m_nSize, delta = 0, n;

        for (n = 0; n < m_nSize && m_pStates[i] != kEmpty; ++n) {
            if (m_pStates[i] == kFull && FUNCS::IsEqual(key, m_pEntries[i].key)) {
                *index = i;
                return TRUE;
            }
            i = Step(hash, i, delta);
        }
        *index = i;
        return FALSE;
    }

    void Grow(int size)
    {
        uchar *states = m_pStates;
        sEntry *entries = m_pEntries;
        int oldSize = m_nSize, i;

        while (!HashIsPrime(size))
            ++size;
        m_nSize = size;
        m_nFull = 0;
        m_nDeleted = 0;
        Init();
        for (i = 0; i < oldSize; ++i) {
            if (states[i] == kFull)
                Insert(entries[i].key, entries[i].value);
        }
        delete[] states;
        delete[] entries;
    }

    int IterNextFrom(int index) const
    {
        for (; index < m_nSize; ++index) {
            if (m_pStates[index] == kFull)
                return index;
        }
        return -1;
    }

    int m_nSize;
    int m_nLog2;
    int m_nFull;
    int m_nDeleted;
    uchar *m_pStates;
    sEntry *m_pEntries;

    cHashTable(const cHashTable &);
    cHashTable &operator=(const cHashTable &);
};

#endif
