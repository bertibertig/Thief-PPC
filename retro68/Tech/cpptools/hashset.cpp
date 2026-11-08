// Thief PPC: x:\prj\tech\libsrc\cpptools\hashset.cpp (and the inline
// parts of hashset.h).
//
// The chain links come from a pool in the original (sHashSetChunk's
// operator new/delete: PoolAlloc for 8-byte requests); lgalloc's pools
// (pool.cpp) are not reconstructed yet, so they come from malloc, which is
// lgalloc's small-block allocator on the Mac.

#include "hashset.h"

// Dromed.exe 0x005D6590 (cHashSetBase::NextPrime): odd and not divisible
// by 3, 5 or 7, not a real prime test.
uint cHashSetBase::NextPrime(uint value)
{
    if ((value & 1) == 0)
        ++value;
    while (value % 3 == 0 || value % 5 == 0 || value % 7 == 0)
        value += 2;
    return value;
}

// Dromed.exe 0x005D60F0
cHashSetBase::cHashSetBase(uint size) : m_nItems(0)
{
    if (size > 0x1FFFFFFF)
        size = 0x1FFFFFFF;
    m_nPts = NextPrime(size);
    m_nResizeAt = m_nPts * 2;
    m_Table = (sHashSetChunk **)malloc(m_nPts * sizeof(sHashSetChunk *));
    memset(m_Table, 0, m_nPts * sizeof(sHashSetChunk *));
}

// Dromed.exe 0x005D6160: frees the links, not the nodes (the subclass's
// destructor deletes those first).
cHashSetBase::~cHashSetBase()
{
    SetEmpty();
    free(m_Table);
}

// Dromed.exe 0x005D61C0
void cHashSetBase::SetEmpty()
{
    sHashSetChunk *chunk, *next;
    uint i;

    if (m_nItems == 0)
        return;
    for (i = 0; i < m_nPts; ++i) {
        for (chunk = m_Table[i]; chunk != NULL; chunk = next) {
            next = chunk->next;
            free(chunk);
        }
        m_Table[i] = NULL;
    }
    m_nItems = 0;
}

sHashSetChunk *cHashSetBase::FindChunk(tHashSetKey key, uint bucket) const
{
    sHashSetChunk *chunk;

    for (chunk = m_Table[bucket]; chunk != NULL; chunk = chunk->next) {
        if (IsEqual(GetKey(chunk->node), key))
            return chunk;
    }
    return NULL;
}

// Dromed.exe 0x005D62A0: the node already in the set with the same key, or
// the new one (CopyNode of it) after inserting it.
tHashSetNode cHashSetBase::Insert(tHashSetNode node)
{
    tHashSetKey key = GetKey(node);
    uint bucket = Hash(key) % m_nPts;
    sHashSetChunk *chunk = FindChunk(key, bucket);
    tHashSetNode copy;

    if (chunk != NULL)
        return chunk->node;
    copy = CopyNode(node);
    chunk = (sHashSetChunk *)malloc(sizeof(sHashSetChunk));
    chunk->node = copy;
    chunk->next = m_Table[bucket];
    m_Table[bucket] = chunk;
    ++m_nItems;
    if (m_nResizeAt != 0 && m_nItems > m_nResizeAt)
        Resize(0);
    return copy;
}

// Dromed.exe 0x004FD480 (inline from hashset.h)
tHashSetNode cHashSetBase::Search(tHashSetKey key) const
{
    sHashSetChunk *chunk = FindChunk(key, Hash(key) % m_nPts);

    return chunk != NULL ? chunk->node : NULL;
}

// Dromed.exe 0x0040A3A0 (inline from hashset.h)
tHashSetHandle cHashSetBase::FindIndex(tHashSetKey key) const
{
    tHashSetHandle handle;
    sHashSetChunk *chunk;

    handle.index = Hash(key) % m_nPts;
    handle.chunk = NULL;
    handle.previous = NULL;
    for (chunk = m_Table[handle.index]; chunk != NULL; chunk = chunk->next) {
        if (IsEqual(GetKey(chunk->node), key)) {
            handle.chunk = chunk;
            break;
        }
        handle.previous = chunk;
    }
    return handle;
}

// Dromed.exe 0x005D6360
tHashSetNode cHashSetBase::RemoveByHandle(const tHashSetHandle &handle)
{
    tHashSetNode node;

    if (handle.chunk == NULL)
        return NULL;
    --m_nItems;
    if (handle.previous == NULL)
        m_Table[handle.index] = handle.chunk->next;
    else
        handle.previous->next = handle.chunk->next;
    node = handle.chunk->node;
    free(handle.chunk);
    return node;
}

// Dromed.exe 0x0062D350 (inline from hashset.h)
tHashSetNode cHashSetBase::GetFirst(tHashSetHandle &handle) const
{
    handle.index = (uint)-1;
    handle.chunk = NULL;
    return ScanNext(handle);
}

// Dromed.exe 0x005D6220: the rest of the current chain, then the next
// non-empty bucket.
tHashSetNode cHashSetBase::ScanNext(tHashSetHandle &handle) const
{
    uint i;

    if (handle.chunk != NULL) {
        handle.previous = handle.chunk;
        handle.chunk = handle.chunk->next;
        if (handle.chunk != NULL)
            return handle.chunk->node;
    }
    for (i = handle.index + 1; i < m_nPts; ++i) {
        if (m_Table[i] != NULL) {
            handle.index = i;
            handle.chunk = m_Table[i];
            handle.previous = NULL;
            return handle.chunk->node;
        }
    }
    handle.previous = NULL;
    handle.chunk = NULL;
    handle.index = m_nPts;
    return NULL;
}

// Dromed.exe 0x005D63B0: size 0 picks three times the item count (17 for
// fewer than six items); the links are moved, not copied.
void cHashSetBase::Resize(uint size)
{
    sHashSetChunk **old = m_Table, *chunk, *next;
    uint oldPts = m_nPts, i, bucket;

    if (m_nPts > 0x1FFFFFFE) {
        m_nResizeAt = 0;
        return;
    }
    if (size >= 0x20000000)
        size = 0x1FFFFFFF;
    else if (size == 0)
        size = m_nItems < 6 ? 0x11 : (m_nItems < 0xAAAAAAA ? m_nItems * 3 : 0x1FFFFFFF);
    m_nPts = NextPrime(size);
    m_nResizeAt = m_nPts < 0x1FFFFFFF ? m_nPts * 2 : 0;
    m_Table = (sHashSetChunk **)malloc(m_nPts * sizeof(sHashSetChunk *));
    if (m_Table == NULL) {
        CriticalMsg1("Hash table resize allocation failed");
        return;
    }
    memset(m_Table, 0, m_nPts * sizeof(sHashSetChunk *));
    for (i = 0; i < oldPts; ++i) {
        for (chunk = old[i]; chunk != NULL; chunk = next) {
            tHashSetKey key = GetKey(chunk->node);

            next = chunk->next;
            bucket = Hash(key) % m_nPts;
            if (FindChunk(key, bucket) != NULL)
                CriticalMsg1("Duplicate item found during resize");
            chunk->next = m_Table[bucket];
            m_Table[bucket] = chunk;
        }
    }
    free(old);
}
