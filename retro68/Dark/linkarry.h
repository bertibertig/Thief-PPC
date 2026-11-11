// Thief PPC: src\object\linkarry.h: the link array, the link store of the
// standard relations: per partition an array of (source, destination)
// pairs indexed by the LinkID's index, with a free list through the
// unused entries (source 0, dest the next free index).
#ifndef LINKARRY_H
#define LINKARRY_H

#include "dynarray.h"
#include "linkbase.h"

enum { kLinkArrayPartitions = 3 };

class LinkArray {
public:
    struct sEntry {
        ObjID source;
        ObjID dest; // the next free index in a free entry
    };

    LinkArray() : m_Relation(RELID_NULL) { Clear(); }

    int InUse(LinkID id) const;
    LinkID Add(ObjID source, ObjID dest);
    void AddAtID(LinkID id, ObjID source, ObjID dest);
    void Remove(LinkID id);
    // Only once: FALSE if it already has one.
    int SetRelation(RelationID id);
    RelationID GetRelation() const { return m_Relation; }
    void Clear();
    const sEntry &Entry(LinkID id) { return m_Entries[LINKID_PARTITION(id)][(uint)LINKID_IDX(id)]; }

    // The links in partition and index order.
    class Iterator {
    public:
        Iterator(LinkArray &array);

        int Done() const { return m_Partition > kLinkArrayPartitions - 1; }
        void Next();
        LinkID ID() const;
        void Link(sLink *link) const;

    private:
        void Skip();

        LinkArray &m_Array;
        int m_Partition;
        uint m_Index;
    };

private:
    cDynArray<sEntry> m_Entries[kLinkArrayPartitions]; // +0x00
    long m_Free[kLinkArrayPartitions];                 // +0x18, -1: none
    RelationID m_Relation;                             // +0x24
};

#endif
