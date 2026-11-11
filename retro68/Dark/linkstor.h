// Thief PPC: src\object\linkstor.h and linksto_.h: the stores that hold a
// relation's links and their data, saved as the tag blocks L$<relation>
// and LD$<relation> (re/formats/links.md), and the table that maps link
// IDs taken by other links on load.
//
// Port change: Save and Load take the ITagFile itself where 1.37 passes an
// IUnknown and asks it for IID_ITagFile.
#ifndef LINKSTOR_H
#define LINKSTOR_H

#include "linkbase.h"

DECLARE_LG_GUID(IID_ILinkStore);
DECLARE_LG_GUID(IID_ILinkDataStore);

struct ILinkQuery;
struct ITagFile;

// Vtable slots 0x0C..0x30 (cLinkArrayLinkStore).
struct ILinkStore : public IUnknown {
    virtual HRESULT AddRelation(RelationID id) = 0;
    virtual HRESULT RemoveRelation(RelationID id) = 0;
    virtual LinkID Add(const sLink *link) = 0;
    virtual HRESULT AddAtID(LinkID id, const sLink *link) = 0;
    virtual HRESULT Remove(LinkID id) = 0;
    virtual int Get(LinkID id, sLink *out) = 0;
    virtual ILinkQuery *GetAll(RelationID id) = 0;
    // partition is the database message (kObjPart* bits, see
    // eObjNotifyMsg).
    virtual HRESULT Save(RelationID id, ITagFile *file, int partition) = 0;
    virtual HRESULT Load(RelationID id, ITagFile *file, int partition) = 0;
    virtual HRESULT Reset(RelationID id) = 0;
};

// Vtable slots 0x0C..0x30 (cLargeLinkDataStore, 0x00686838).
struct ILinkDataStore : public IUnknown {
    virtual HRESULT AddRelation(RelationID id) = 0;
    virtual HRESULT RemoveRelation(RelationID id) = 0;
    virtual HRESULT Add(LinkID id) = 0;
    virtual HRESULT Remove(LinkID id) = 0;
    virtual HRESULT Set(LinkID id, void *data) = 0;
    virtual void *Get(LinkID id) = 0;
    virtual ulong DataSize() = 0;
    virtual HRESULT Save(RelationID id, ITagFile *file, int partition) = 0;
    virtual HRESULT Load(RelationID id, ITagFile *file, int partition) = 0;
    virtual HRESULT Reset(RelationID id) = 0;
};

// Save and Load of the L$ block (the rest is the store's).
class cBaseLinkStore : public ILinkStore {
public:
    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual HRESULT Save(RelationID id, ITagFile *file, int partition);
    virtual HRESULT Load(RelationID id, ITagFile *file, int partition);
};

// Save, Load and Reset of the LD$ block, a reference count and the size
// (vtable 0x00686870).
class cBaseLinkDataStore : public ILinkDataStore {
public:
    cBaseLinkDataStore(ulong size) : m_nRefs(1), m_nSize(size) {}
    virtual ~cBaseLinkDataStore() {}

    virtual HRESULT QueryInterface(REFIID id, void **ppObject);
    virtual ULONG AddRef() { return ++m_nRefs; }
    virtual ULONG Release();

    // Folded "return 0" slots in 1.37.
    virtual HRESULT AddRelation(RelationID) { return S_OK; }
    virtual HRESULT RemoveRelation(RelationID) { return S_OK; }
    virtual HRESULT Add(LinkID) { return S_OK; }
    virtual HRESULT Remove(LinkID) { return S_OK; }
    // Dromed.exe 0x005DAA80 (folded)
    virtual ulong DataSize() { return m_nSize; }
    virtual HRESULT Save(RelationID id, ITagFile *file, int partition);
    virtual HRESULT Load(RelationID id, ITagFile *file, int partition);
    virtual HRESULT Reset(RelationID id);

protected:
    ulong m_nRefs; // +0x04
    ulong m_nSize; // +0x08
};

// The link map of a load: a loaded link whose ID was taken got a new one.
void ClearLinkMappingTable();
void AddLinkMappingToTable(LinkID target, LinkID source);
LinkID LinkRemapOnLoad(LinkID id);

#endif
