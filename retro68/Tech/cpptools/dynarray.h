// Thief PPC: x:\prj\tech\h\dynarray.h and cpptools\dynarray.cpp, the
// growable array of the tech libraries. The storage grows and shrinks in
// steps of 4 elements through cDABaseSrvFns::DoResize (malloc/realloc);
// out-of-range indexes are CriticalMsg'd as in the original.
#ifndef DYNARRAY_H
#define DYNARRAY_H

#include "lg.h"

struct cDABaseSrvFns {
    // Dromed.exe 0x005D5610: (re)allocate *items to count elements of
    // size bytes, or free it when count is 0.
    static int DoResize(void **items, uint size, uint count);
};

template <class T>
class cDynArray {
public:
    cDynArray() : m_pItems(NULL), m_nItems(0) {}
    ~cDynArray()
    {
        if (m_pItems != NULL)
            cDABaseSrvFns::DoResize((void **)&m_pItems, sizeof(T), 0);
    }

    uint Size() const { return m_nItems; }
    T *AsPointer() { return m_pItems; }

    T &operator[](uint index)
    {
        if (index >= m_nItems)
            CriticalMsg(LogFmt("Index %d out of range", index), "x:\\prj\\tech\\h\\dynarray.h", 400);
        return m_pItems[index];
    }
    const T &operator[](uint index) const
    {
        if (index >= m_nItems)
            CriticalMsg(LogFmt("Index %d out of range", index), "x:\\prj\\tech\\h\\dynarray.h", 400);
        return m_pItems[index];
    }

    uint Append(const T &item)
    {
        Grow(m_nItems + 1);
        m_pItems[m_nItems] = item;
        return m_nItems++;
    }

    void DeleteItem(uint index)
    {
        if (index >= m_nItems)
            CriticalMsg(LogFmt("Index %d out of range", index), "x:\\prj\\tech\\h\\dynarray.h", 0x289);
        if (index < m_nItems - 1)
            memmove(m_pItems + index, m_pItems + index + 1, (m_nItems - 1 - index) * sizeof(T));
        Grow(m_nItems - 1);
        --m_nItems;
    }

    void SetSize(uint count)
    {
        Grow(count);
        m_nItems = count;
    }

    void SetEmpty() { SetSize(0); }

private:
    // The storage holds count rounded up to a multiple of 4.
    void Grow(uint count)
    {
        uint wanted = (count + 3) & ~3u;
        if (((m_nItems + 3) & ~3u) != wanted)
            cDABaseSrvFns::DoResize((void **)&m_pItems, sizeof(T), wanted);
    }

    cDynArray(const cDynArray &);
    cDynArray &operator=(const cDynArray &);

    T *m_pItems;
    uint m_nItems;
};

#endif
