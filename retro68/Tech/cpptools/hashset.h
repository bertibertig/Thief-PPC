// Thief PPC: x:\prj\tech\h\hashset.h and x:\prj\tech\libsrc\cpptools
// (hashset.cpp): the chained hash set the tech libraries keep their tables
// in. A set holds pointers to nodes; a subclass says where a node's key is
// (GetKey), how keys hash (Hash) and compare (IsEqual). The bucket count is
// a "prime" (odd, not divisible by 3, 5, 7: NextPrime) and grows when the
// set holds more than twice as many items.
//
// Slot order of the cHashSetBase vtable in Dromed.exe: 0x00 destructor,
// 0x08 IsEqual, 0x0C GetKey, 0x10 Hash, 0x14 CopyNode (0x04 is not called
// by the reconstructed code).
#ifndef HASHSET_H
#define HASHSET_H

#include "lg.h"

struct tHashSetNode__;
struct tHashSetKey__;
typedef tHashSetNode__ *tHashSetNode;
typedef tHashSetKey__ *tHashSetKey;

// Iteration state: bucket index, the chain link, the link before it.
struct tHashSetHandle {
    uint index;
    struct sHashSetChunk *chunk;
    struct sHashSetChunk *previous;
};

// One chain link (8 bytes, pooled in the original).
struct sHashSetChunk {
    tHashSetNode node;
    sHashSetChunk *next;
};

class cHashSetBase {
public:
    cHashSetBase(uint size);
    virtual ~cHashSetBase();

    void SetEmpty();
    void Resize(uint size);
    uint GetCount() const { return m_nItems; }

protected:
    virtual int IsEqual(tHashSetKey left, tHashSetKey right) const = 0;
    virtual tHashSetKey GetKey(tHashSetNode node) const = 0;
    virtual uint Hash(tHashSetKey key) const = 0;
    virtual tHashSetNode CopyNode(tHashSetNode node) const { return node; }

    tHashSetNode Insert(tHashSetNode node);
    tHashSetNode Search(tHashSetKey key) const;
    tHashSetHandle FindIndex(tHashSetKey key) const;
    tHashSetNode RemoveByHandle(const tHashSetHandle &handle);
    tHashSetNode GetFirst(tHashSetHandle &handle) const;
    tHashSetNode ScanNext(tHashSetHandle &handle) const;

    static uint NextPrime(uint value);

private:
    sHashSetChunk *FindChunk(tHashSetKey key, uint bucket) const;

    sHashSetChunk **m_Table;
    uint m_nPts;
    uint m_nItems;
    uint m_nResizeAt;
};

// The typed front end (hashset.h): nodes of type NODE, keys of type KEY,
// FUNCS::Hash(KEY) and FUNCS::IsEqual(KEY, KEY).
template <class NODE, class KEY, class FUNCS>
class cHashSet : public cHashSetBase {
public:
    cHashSet(uint size = 101) : cHashSetBase(size) {}

    NODE Insert(NODE node) { return (NODE)cHashSetBase::Insert((tHashSetNode)node); }
    NODE Search(KEY key) const { return (NODE)cHashSetBase::Search((tHashSetKey)key); }
    NODE RemoveByKey(KEY key) { return (NODE)RemoveByHandle(FindIndex((tHashSetKey)key)); }
    NODE GetFirst(tHashSetHandle &handle) const { return (NODE)cHashSetBase::GetFirst(handle); }
    NODE GetNext(tHashSetHandle &handle) const { return (NODE)cHashSetBase::ScanNext(handle); }

protected:
    virtual int IsEqual(tHashSetKey left, tHashSetKey right) const
    {
        return FUNCS::IsEqual((KEY)left, (KEY)right);
    }
    virtual uint Hash(tHashSetKey key) const { return FUNCS::Hash((KEY)key); }
};

#endif
