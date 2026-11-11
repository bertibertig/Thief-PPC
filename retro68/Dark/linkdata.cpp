// Thief PPC: src\object\linkdata.cpp: the managed link data store, the
// data of a relation in the shared table of LinkDatabases.

#include "linkdb.h"
#include "linkstor.h"

class cLargeLinkDataStore : public cBaseLinkDataStore {
public:
    cLargeLinkDataStore(ulong size, LinkDataTable *table) : cBaseLinkDataStore(size), m_pTable(table) {}

    virtual HRESULT Remove(LinkID id);
    virtual HRESULT Set(LinkID id, void *data);
    virtual void *Get(LinkID id);

private:
    LinkDataTable *m_pTable; // +0x0C
};

// Dromed.exe 0x004E9F30: the node is made on first use.
HRESULT cLargeLinkDataStore::Set(LinkID id, void *data)
{
    sLinkDataNode *node = m_pTable->Search(id);

    if (node == NULL) {
        node = (sLinkDataNode *)new char[sizeof(sLinkDataNode) + m_nSize];
        node->id = id;
        node = m_pTable->Insert(node);
    }
    if (data != node + 1)
        memcpy(node + 1, data, m_nSize);
    return S_OK;
}

// Dromed.exe 0x004E9FD0
void *cLargeLinkDataStore::Get(LinkID id)
{
    sLinkDataNode *node = m_pTable->Search(id);

    return node != NULL ? node + 1 : NULL;
}

// Dromed.exe 0x004EA040
HRESULT cLargeLinkDataStore::Remove(LinkID id)
{
    sLinkDataNode *node = m_pTable->Search(id);

    if (node != NULL) {
        m_pTable->RemoveByKey(id);
        delete[] (char *)node;
    }
    return S_OK;
}

// Dromed.exe 0x004EA150
ILinkDataStore *CreateManagedLinkDataStore(ulong size)
{
    return new cLargeLinkDataStore(size, &LinkDatabases::DBs()->DataTable());
}
