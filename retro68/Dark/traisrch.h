// Thief PPC: src\object\traisrch.h: object queries the trait system builds
// on: a filter over another query, and a depth-first search over the
// successors of each object.
#ifndef TRAISRCH_H
#define TRAISRCH_H

#include "objquery.h"

// The objects of inner that Filter lets through (Filter is slot 0x1C).
class cFilterObjectQuery : public cBaseObjectQuery {
public:
    cFilterObjectQuery(IObjectQuery *inner) : m_pInner(inner) { m_pInner->AddRef(); }
    virtual ~cFilterObjectQuery() { SafeRelease(m_pInner); }

    // Dromed.exe 0x004F8F00
    virtual int Done() { return m_pInner->Done(); }
    // Dromed.exe 0x004F8F10
    virtual ObjID Object() { return m_pInner->Object(); }
    virtual HRESULT Next();

protected:
    // Dromed.exe 0x004F8EF0
    virtual int Filter(ObjID) { return TRUE; }
    // To the first object Filter lets through; the subclass constructors
    // call it.
    void Skip();

private:
    IObjectQuery *m_pInner; // +0x08
};

class cConcretenessFilterQuery : public cFilterObjectQuery {
public:
    cConcretenessFilterQuery(IObjectQuery *inner, eObjConcreteness which) : cFilterObjectQuery(inner), m_Which(which)
    {
        Skip();
    }

protected:
    virtual int Filter(ObjID obj);

private:
    eObjConcreteness m_Which; // +0x0C
};

// The start object, then depth first the successors of each object
// (Successors is slot 0x1C). A stack of the open successor queries, with
// a NULL entry at the bottom.
class cDepthFirstObjectQuery : public cBaseObjectQuery {
public:
    cDepthFirstObjectQuery(ObjID obj);
    virtual ~cDepthFirstObjectQuery();

    // Dromed.exe 0x004F8B10
    virtual int Done() { return m_CurObj == OBJ_NULL; }
    // Dromed.exe 0x004F8B30
    virtual ObjID Object() { return m_CurObj; }
    virtual HRESULT Next();

protected:
    virtual IObjectQuery *Successors(ObjID obj) = 0;

private:
    struct sNode {
        sNode *next;
        IObjectQuery *query;
    };

    IObjectQuery *Top() const { return m_pTop->query; }
    void Push(IObjectQuery *query);
    // The top query, off the stack (the caller releases it).
    IObjectQuery *Pop();
    int Expand();
    int Contract();

    sNode *m_pTop;   // +0x08
    ObjID m_CurObj;  // +0x10
};

#endif
