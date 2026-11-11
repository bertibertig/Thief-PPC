// Thief PPC: src\object\linkset.h: a set of link IDs (a doubly linked
// list, 12 bytes: head, tail, count), the unit the by-object query
// databases keep per object or object pair.
#ifndef LINKSET_H
#define LINKSET_H

#include "linkbase.h"

struct ILinkQuery;

// The links a pattern query lets through: zero fields match anything.
struct sLinkTemplate {
    ObjID source;
    ObjID dest;
    RelationID flavor;
};

struct sLinkSetNode {
    sLinkSetNode *next;
    sLinkSetNode *prev;
    LinkID id;
};

class cLinkSet {
public:
    cLinkSet() : m_pHead(NULL), m_pTail(NULL), m_nCount(0) {}
    ~cLinkSet();

    sLinkSetNode *GetFirst() const { return m_pHead; }
    int IsEmpty() const { return m_pHead == NULL; }
    void Append(LinkID id);
    void Prepend(LinkID id);
    // node goes in front of before.
    void InsertBefore(sLinkSetNode *before, LinkID id);
    void Remove(sLinkSetNode *node);

    // Every link of the set (that LinkValid lets through for lock).
    ILinkQuery *Query(int lock);
    // The links that match pattern.
    ILinkQuery *PatternQuery(const sLinkTemplate *pattern, int lock);

private:
    sLinkSetNode *m_pHead; // +0x00
    sLinkSetNode *m_pTail; // +0x04

public:
    int m_nCount; // +0x08, kept by the both-known database only
};

#endif
