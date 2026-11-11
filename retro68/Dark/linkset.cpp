// Thief PPC: src\object\linkset.cpp: the queries over a link set. A query
// keeps the node after the current one, so the current link may be
// removed while the query walks.

#include "linkset.h"

#include "linkman.h"
#include "lnkquery.h"

// The cDList node functions (dlist.h, inline in 1.37).
cLinkSet::~cLinkSet()
{
    while (m_pHead != NULL)
        Remove(m_pHead);
}

void cLinkSet::Append(LinkID id)
{
    sLinkSetNode *node = new sLinkSetNode;

    node->id = id;
    node->next = NULL;
    node->prev = m_pTail;
    if (m_pTail != NULL)
        m_pTail->next = node;
    else
        m_pHead = node;
    m_pTail = node;
}

void cLinkSet::Prepend(LinkID id)
{
    sLinkSetNode *node = new sLinkSetNode;

    node->id = id;
    node->prev = NULL;
    node->next = m_pHead;
    if (m_pHead != NULL)
        m_pHead->prev = node;
    else
        m_pTail = node;
    m_pHead = node;
}

void cLinkSet::InsertBefore(sLinkSetNode *before, LinkID id)
{
    sLinkSetNode *node = new sLinkSetNode;

    node->id = id;
    node->next = before;
    node->prev = before->prev;
    if (before->prev != NULL)
        before->prev->next = node;
    else
        m_pHead = node;
    before->prev = node;
}

void cLinkSet::Remove(sLinkSetNode *node)
{
    if (node->next != NULL)
        node->next->prev = node->prev;
    else
        m_pTail = node->prev;
    if (node->prev != NULL)
        node->prev->next = node->next;
    else
        m_pHead = node->next;
    delete node;
}

class cSimpleLinkSetQuery : public cBaseLinkQuery {
public:
    cSimpleLinkSetQuery(sLinkSetNode *first, int lock);

    // Dromed.exe 0x004F8B10 (folded)
    virtual int Done() { return m_pNode == NULL; }
    virtual HRESULT Link(sLink *link);
    // Dromed.exe 0x004EC9E0
    virtual LinkID ID() { return m_pNode->id; }
    virtual HRESULT Next();

private:
    // Dromed.exe 0x004EC720
    int Eligible(LinkID id) { return g_pLinkMan->LinkValid(id, m_Lock); }
    void Advance()
    {
        if (m_pNode != NULL)
            m_pNode = m_pNext;
        if (m_pNext != NULL)
            m_pNext = m_pNext->next;
    }

    sLinkSetNode *m_pNode; // +0x10
    sLinkSetNode *m_pNext; // +0x14
};

// Part of Dromed.exe 0x004EC960
cSimpleLinkSetQuery::cSimpleLinkSetQuery(sLinkSetNode *first, int lock)
    : cBaseLinkQuery(lock), m_pNode(first), m_pNext(first != NULL ? first->next : NULL)
{
    while (m_pNode != NULL && !Eligible(m_pNode->id))
        Advance();
}

// Dromed.exe 0x004EC6F0
HRESULT cSimpleLinkSetQuery::Link(sLink *link)
{
    if (m_pNode == NULL)
        return E_FAIL;
    g_pLinkMan->Get(m_pNode->id, link);
    return S_OK;
}

// Dromed.exe 0x004EC740
HRESULT cSimpleLinkSetQuery::Next()
{
    Advance();
    while (m_pNode != NULL) {
        if (Eligible(m_pNode->id))
            return S_OK;
        Advance();
    }
    return E_FAIL;
}

class cLinkSetQuery : public cBaseLinkQuery {
public:
    cLinkSetQuery(const sLinkTemplate *pattern, sLinkSetNode *first, int lock);

    // Dromed.exe 0x004EC7B0
    virtual int Done() { return m_pNode == NULL; }
    virtual HRESULT Link(sLink *link);
    // Dromed.exe 0x004ECAC0
    virtual LinkID ID() { return m_pNode->id; }
    virtual HRESULT Next();

private:
    int Eligible(LinkID id);
    void Advance()
    {
        if (m_pNode != NULL)
            m_pNode = m_pNext;
        if (m_pNext != NULL)
            m_pNext = m_pNext->next;
    }

    sLinkTemplate m_Pattern; // +0x10
    sLinkSetNode *m_pNode;   // +0x1A
    sLinkSetNode *m_pNext;   // +0x1E
};

// Part of Dromed.exe 0x004ECA20
cLinkSetQuery::cLinkSetQuery(const sLinkTemplate *pattern, sLinkSetNode *first, int lock)
    : cBaseLinkQuery(lock), m_Pattern(*pattern), m_pNode(first), m_pNext(first != NULL ? first->next : NULL)
{
    while (m_pNode != NULL && !Eligible(m_pNode->id))
        Advance();
}

// Dromed.exe 0x004EC800: the sets are kept per source, so with any
// destination the source is not checked.
int cLinkSetQuery::Eligible(LinkID id)
{
    RelationID flavor = LINKID_RELATION(id);
    sLink link;

    if (!g_pLinkMan->LinkValid(id, m_Lock))
        return FALSE;
    if (m_Pattern.flavor != flavor && m_Pattern.flavor != RELID_WILDCARD && flavor != RELID_WILDCARD)
        return FALSE;
    if (m_Pattern.dest == LINKOBJ_WILDCARD)
        return TRUE;
    memset(&link, 0, sizeof(link));
    g_pLinkMan->Get(id, &link);
    return (link.flavor == m_Pattern.flavor || link.flavor == RELID_WILDCARD || m_Pattern.flavor == RELID_WILDCARD)
           && (link.source == m_Pattern.source || link.source == LINKOBJ_WILDCARD
               || m_Pattern.source == LINKOBJ_WILDCARD)
           && (link.dest == m_Pattern.dest || link.dest == LINKOBJ_WILDCARD || m_Pattern.dest == LINKOBJ_WILDCARD);
}

// Dromed.exe 0x004EC7D0
HRESULT cLinkSetQuery::Link(sLink *link)
{
    if (m_pNode == NULL)
        return E_FAIL;
    g_pLinkMan->Get(m_pNode->id, link);
    return S_OK;
}

// Dromed.exe 0x004EC8F0
HRESULT cLinkSetQuery::Next()
{
    Advance();
    while (m_pNode != NULL) {
        if (Eligible(m_pNode->id))
            return S_OK;
        Advance();
    }
    return E_FAIL;
}

// Dromed.exe 0x004EC960
ILinkQuery *cLinkSet::Query(int lock)
{
    return new cSimpleLinkSetQuery(m_pHead, lock);
}

// Dromed.exe 0x004ECA20
ILinkQuery *cLinkSet::PatternQuery(const sLinkTemplate *pattern, int lock)
{
    return new cLinkSetQuery(pattern, m_pHead, lock);
}
