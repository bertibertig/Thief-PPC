// Thief PPC: src\object\linkboth.h: the query database for a known source
// and destination: a link set per object pair.
#ifndef LINKBOTH_H
#define LINKBOTH_H

#include "hashpp.h"
#include "linkqdb.h"
#include "linkset.h"

// An object pair; the key keeps the low 16 bits of each ID.
struct sTwoObjKey {
    short source;
    short dest;

    // Dromed.exe 0x004E8830 area: the destination is sign-extended into
    // the high half.
    static uint Hash(const sTwoObjKey &key) { return (uint)(((long)key.source << 16) | (long)key.dest); }
    static BOOL IsEqual(const sTwoObjKey &a, const sTwoObjKey &b) { return a.source == b.source && a.dest == b.dest; }
};

class cBothObjTable : public cHashTable<sTwoObjKey, cLinkSet *, sTwoObjKey> {
public:
    // Dromed.exe 0x004E7A60
    virtual ~cBothObjTable();
};

class cBothKnownQueryDatabase : public cBaseLinkQueryDatabase {
public:
    // table NULL: a table of its own.
    cBothKnownQueryDatabase(cBothObjTable *table);
    virtual ~cBothKnownQueryDatabase();

    virtual HRESULT AddRelation(RelationID id);
    virtual HRESULT Add(LinkID id, const sLink *link);
    virtual HRESULT Remove(LinkID id, const sLink *link);
    virtual HRESULT Reset(RelationID id);
    virtual ILinkQuery *QueryComplex(ObjID source, ObjID dest, RelationID flavor, int lock);

private:
    struct sRelNode {
        sRelNode *next;
        RelationID id;
    };

    int HasRelation(RelationID id) const;

    cBothObjTable *m_pTable; // +0x08
    sRelNode *m_pRels;       // +0x0C, the relations it serves
    int m_nRels;             // +0x14
    int m_bOwns;             // +0x18
};

ILinkQueryDatabase *CreateBothKnownLinkQueryDatabase();

#endif
