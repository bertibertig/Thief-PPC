// Thief PPC: x:\prj\tech\libsrc\inputbnd\aatree.h, the input binder's
// string-keyed tree (an AA tree in 1.37: nodes of 0x1E bytes with key,
// item, left, right, parent, level and a visited flag; the tree keeps its
// node count, root, nil node and last found node).
//
// What the binder relies on is kept: keys compare with strcmp; a key may
// be in the tree more than once (a new node goes left of an equal one, so
// in order it comes before the older ones); the in-order walk
// (ResetVisited, GetNextInOrder) can start behind a given item
// (VisitBefore). The port keeps the nodes in one sorted array instead of
// the balanced tree: the binder's trees hold a few hundred entries at most.
// Items are owned by the tree once added; strings (aatree<char>) are
// arrays.
#ifndef AATREE_H
#define AATREE_H

#include <string.h>

inline void AATreeFreeItem(char *item)
{
    delete[] item;
}

inline void AATreeFreeItem(unsigned char *item)
{
    delete[] item;
}

template <class T> inline void AATreeFreeItem(T *item)
{
    delete item;
}

template <class T> class aatree {
public:
    aatree() : m_pNodes(NULL), m_nNodes(0), m_nSize(0), m_iVisit(0) {}
    ~aatree() { DeleteAll(1); }

    int GetNumNodes() const { return m_nNodes; }

    // The first item under key, NULL if none.
    T *Find(const char *key) const
    {
        int i = Lower(key);

        return i < m_nNodes && strcmp(m_pNodes[i].key, key) == 0 ? m_pNodes[i].item : NULL;
    }

    // The nodes in order: the index of key's first node (-1 if none);
    // equal keys follow it.
    int FindIndex(const char *key) const
    {
        int i = Lower(key);

        return i < m_nNodes && strcmp(m_pNodes[i].key, key) == 0 ? i : -1;
    }

    const char *GetKey(int i) const { return m_pNodes[i].key; }
    T *GetItem(int i) const { return m_pNodes[i].item; }

    void Add(const char *key, T *item)
    {
        int i = Lower(key);

        if (m_nNodes == m_nSize) {
            sNode *nodes = new sNode[m_nSize = m_nSize ? m_nSize * 2 : 16];

            if (m_nNodes)
                memcpy(nodes, m_pNodes, m_nNodes * sizeof(sNode));
            delete[] m_pNodes;
            m_pNodes = nodes;
        }
        memmove(&m_pNodes[i + 1], &m_pNodes[i], (m_nNodes - i) * sizeof(sNode));
        m_pNodes[i].key = new char[strlen(key) + 1];
        strcpy(m_pNodes[i].key, key);
        m_pNodes[i].item = item;
        ++m_nNodes;
        if (m_iVisit > i)
            ++m_iVisit;
    }

    // The item under key replaced (the old one freed); FALSE if none.
    int ChangeInfo(const char *key, T *item)
    {
        int i = Lower(key);

        if (i >= m_nNodes || strcmp(m_pNodes[i].key, key) != 0)
            return 0;
        if (m_pNodes[i].item != item)
            AATreeFreeItem(m_pNodes[i].item);
        m_pNodes[i].item = item;
        return 1;
    }

    // Removes the node of key (with that item when item is not NULL),
    // freeing the item if free; FALSE if there is none.
    int Delete(const char *key, int free, T *item)
    {
        int i;

        for (i = Lower(key); i < m_nNodes && strcmp(m_pNodes[i].key, key) == 0; ++i) {
            if (item != NULL && m_pNodes[i].item != item)
                continue;
            if (free)
                AATreeFreeItem(m_pNodes[i].item);
            delete[] m_pNodes[i].key;
            memmove(&m_pNodes[i], &m_pNodes[i + 1], (m_nNodes - i - 1) * sizeof(sNode));
            --m_nNodes;
            if (m_iVisit > i)
                --m_iVisit;
            return 1;
        }
        return 0;
    }

    void DeleteAll(int free)
    {
        int i;

        for (i = 0; i < m_nNodes; ++i) {
            if (free)
                AATreeFreeItem(m_pNodes[i].item);
            delete[] m_pNodes[i].key;
        }
        delete[] m_pNodes;
        m_pNodes = NULL;
        m_nNodes = m_nSize = m_iVisit = 0;
    }

    // In-order walk: ResetVisited starts it, GetNextInOrder returns the
    // next item (its key into key when not NULL), NULL at the end.
    void ResetVisited(void *) { m_iVisit = 0; }

    // The walk continues behind item.
    void VisitBefore(T *item, void *)
    {
        int i;

        for (i = 0; i < m_nNodes; ++i)
            if (m_pNodes[i].item == item) {
                m_iVisit = i + 1;
                return;
            }
    }

    T *GetNextInOrder(char *key)
    {
        if (m_iVisit >= m_nNodes)
            return NULL;
        if (key != NULL)
            strcpy(key, m_pNodes[m_iVisit].key);
        return m_pNodes[m_iVisit++].item;
    }

private:
    struct sNode {
        char *key;
        T *item;
    };

    // The first node whose key is not less than key.
    int Lower(const char *key) const
    {
        int low = 0, high = m_nNodes, mid;

        while (low < high) {
            mid = (low + high) / 2;
            if (strcmp(m_pNodes[mid].key, key) < 0)
                low = mid + 1;
            else
                high = mid;
        }
        return low;
    }

    sNode *m_pNodes;
    int m_nNodes, m_nSize;
    int m_iVisit;
};

#endif
