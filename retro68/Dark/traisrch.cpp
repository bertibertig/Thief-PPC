// Thief PPC: src\object\traisrch.cpp: the depth-first object search and
// the filter queries (the inline filter functions are compiled into
// trait.obj in Dromed.exe).

#include "traisrch.h"

// Dromed.exe 0x004F8F20
HRESULT cFilterObjectQuery::Next()
{
    m_pInner->Next();
    Skip();
    return S_OK;
}

void cFilterObjectQuery::Skip()
{
    for (; !m_pInner->Done(); m_pInner->Next()) {
        if (Filter(m_pInner->Object()))
            break;
    }
}

// Dromed.exe 0x004F8C80
int cConcretenessFilterQuery::Filter(ObjID obj)
{
    switch (m_Which) {
    case kObjectConcrete:
        return OBJ_IS_CONCRETE(obj);
    case kObjectAbstract:
        return OBJ_IS_ABSTRACT(obj);
    case kObjectAll:
        return TRUE;
    }
    return FALSE;
}

cDepthFirstObjectQuery::cDepthFirstObjectQuery(ObjID obj) : m_pTop(NULL), m_CurObj(obj)
{
    Push(NULL);
}

// Dromed.exe 0x004FA190
cDepthFirstObjectQuery::~cDepthFirstObjectQuery()
{
    IObjectQuery *query;

    while (Top() != NULL) {
        query = Pop();
        query->Release();
    }
    Pop();
}

void cDepthFirstObjectQuery::Push(IObjectQuery *query)
{
    sNode *node = new sNode;

    node->next = m_pTop;
    node->query = query;
    m_pTop = node;
}

IObjectQuery *cDepthFirstObjectQuery::Pop()
{
    sNode *node = m_pTop;
    IObjectQuery *query = node->query;

    m_pTop = node->next;
    delete node;
    return query;
}

// Dromed.exe 0x004F8B40
HRESULT cDepthFirstObjectQuery::Next()
{
    if (!Expand() && !Contract()) {
        m_CurObj = OBJ_NULL;
        return S_OK;
    }
    m_CurObj = Top()->Object();
    return S_OK;
}

// Dromed.exe 0x004F8B80: one level deeper, into the successors of the
// current object.
int cDepthFirstObjectQuery::Expand()
{
    IObjectQuery *query;

    if (m_CurObj == OBJ_NULL)
        return FALSE;
    query = Successors(m_CurObj);
    Push(query);
    return !query->Done();
}

// Dromed.exe 0x004F8C10: back up to the next query with objects left.
int cDepthFirstObjectQuery::Contract()
{
    if (Top() == NULL)
        return FALSE;
    while (Top()->Done()) {
        Pop()->Release();
        if (Top() == NULL)
            return FALSE;
        Top()->Next();
    }
    return TRUE;
}
