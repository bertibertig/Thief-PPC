// Thief PPC: src\object\proplist.h: a store in a linked list
// (kPropertyImplLlist). New values go to the front, so a walk (and the
// save) runs from the newest to the oldest.
#ifndef PROPLIST_H
#define PROPLIST_H

#include "propsto_.h"

// cListPropertyStore: Create e.g. 0x0040F690, Copy 0x0040F720, Reset
// 0x004B8A70 (shared by every instance), Describe 0x004F45F0.
template <class OPS>
class cListPropertyStore : public cPropertyStore<OPS> {
public:
    // 0x10 bytes in 1.37: next, previous, object, value.
    struct sNode {
        sNode *next, *prev;
        ObjID obj;
        sDatum value;
    };

    cListPropertyStore() : m_pFirst(NULL), m_pLast(NULL) {}
    ~cListPropertyStore()
    {
        while (m_pFirst != NULL)
            Remove(m_pFirst);
    }

    virtual const sPropertyStoreDesc *Describe()
    {
        static const sPropertyStoreDesc desc = { "Linked List" };
        return &desc;
    }

    // Does not look for obj first (the property checks Relevant).
    virtual sDatum Create(ObjID obj)
    {
        sDatum value = this->m_Ops.New();

        Prepend(obj, value);
        return value;
    }

    virtual HRESULT Delete(ObjID obj)
    {
        sNode *node = Search(obj);

        if (node == NULL)
            return S_FALSE;
        this->m_Ops.Delete(node->value);
        Remove(node);
        return S_OK;
    }

    virtual int Relevant(ObjID obj) { return Search(obj) != NULL; }

    virtual int Get(ObjID obj, sDatum *value)
    {
        sNode *node = Search(obj);

        if (node == NULL)
            return FALSE;
        *value = node->value;
        return TRUE;
    }

    virtual HRESULT Set(ObjID obj, sDatum value)
    {
        sNode *node = Search(obj);

        if (node != NULL) {
            this->m_Ops.Copy(&node->value, value);
            return S_FALSE;
        }
        Prepend(obj, this->m_Ops.CopyNew(value));
        return S_OK;
    }

    virtual sDatum Copy(ObjID to, ObjID from)
    {
        sNode *source = Search(from), *target;

        if (source == NULL)
            return sDatum();
        target = Search(to);
        if (target != NULL) {
            this->m_Ops.Copy(&target->value, source->value);
            return target->value;
        }
        return Prepend(to, this->m_Ops.CopyNew(source->value))->value;
    }

    virtual HRESULT Reset()
    {
        sNode *node, *next;

        for (node = m_pFirst; node != NULL; node = next) {
            next = node->next;
            this->m_Ops.Delete(node->value);
            Remove(node);
        }
        return S_OK;
    }

    virtual HRESULT IterStart(sPropertyObjIter *iter)
    {
        iter->state[0] = m_pFirst;
        return S_OK;
    }

    virtual int IterNext(sPropertyObjIter *iter, ObjID *obj, sDatum *value)
    {
        sNode *node = (sNode *)iter->state[0];

        if (node == NULL)
            return FALSE;
        if (obj != NULL)
            *obj = node->obj;
        if (value != NULL)
            *value = node->value;
        iter->state[0] = node->next;
        return TRUE;
    }

    virtual HRESULT IterStop(sPropertyObjIter *) { return S_OK; }

protected:
    sNode *Search(ObjID obj) const
    {
        sNode *node;

        for (node = m_pFirst; node != NULL; node = node->next) {
            if (node->obj == obj)
                return node;
        }
        return NULL;
    }

    sNode *Prepend(ObjID obj, sDatum value)
    {
        sNode *node = new sNode;

        node->obj = obj;
        node->value = value;
        node->prev = NULL;
        node->next = m_pFirst;
        if (m_pFirst != NULL)
            m_pFirst->prev = node;
        else
            m_pLast = node;
        m_pFirst = node;
        return node;
    }

    void Remove(sNode *node)
    {
        if (node->prev != NULL)
            node->prev->next = node->next;
        else
            m_pFirst = node->next;
        if (node->next != NULL)
            node->next->prev = node->prev;
        else
            m_pLast = node->prev;
        delete node;
    }

    sNode *m_pFirst;   // +0x18
    sNode *m_pLast;    // +0x1C
};

#endif
