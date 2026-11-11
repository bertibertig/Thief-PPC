// Thief PPC: x:\prj\tech\h\dlist.h and dlistsim.h: the doubly linked
// list the tech libraries and the game use for small sets. A node is
// { next, prev, item } (12 bytes for a pointer or int item), a list
// { first, last }; inline everywhere in Dromed.exe (e.g. Prepend
// 0x0043E190, Delete 0x0043E210 for cSimpleDList<int>).
#ifndef DLIST_H
#define DLIST_H

#include "lg.h"

template <class T>
struct cSimpleDListNode {
    cSimpleDListNode *next; // +0x00
    cSimpleDListNode *prev; // +0x04
    T item;                 // +0x08
};

template <class T>
class cSimpleDList {
public:
    typedef cSimpleDListNode<T> cNode;

    cSimpleDList() : m_pFirst(NULL), m_pLast(NULL) {}
    ~cSimpleDList() { DestroyAll(); }

    cNode *GetFirst() const { return m_pFirst; }
    cNode *GetLast() const { return m_pLast; }

    void Prepend(const T &item)
    {
        cNode *node = new cNode;

        node->item = item;
        node->prev = NULL;
        node->next = m_pFirst;
        if (m_pFirst == NULL)
            m_pLast = node;
        else
            m_pFirst->prev = node;
        m_pFirst = node;
    }
    void Append(const T &item)
    {
        cNode *node = new cNode;

        node->item = item;
        node->next = NULL;
        node->prev = m_pLast;
        if (m_pLast == NULL)
            m_pFirst = node;
        else
            m_pLast->next = node;
        m_pLast = node;
    }
    // Unlinks and frees the node.
    void Delete(cNode *node)
    {
        if (node->next == NULL)
            m_pLast = node->prev;
        else
            node->next->prev = node->prev;
        if (node->prev == NULL)
            m_pFirst = node->next;
        else
            node->prev->next = node->next;
        delete node;
    }
    void DestroyAll()
    {
        while (m_pFirst != NULL)
            Delete(m_pFirst);
    }

private:
    cNode *m_pFirst; // +0x00
    cNode *m_pLast;  // +0x04

    cSimpleDList(const cSimpleDList &);
    cSimpleDList &operator=(const cSimpleDList &);
};

#endif
