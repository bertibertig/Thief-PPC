// Thief PPC: src\object\traitnul.cpp: the empty trait, which no object
// has.

#include "traitnul.h"

#include "trait_.h"

static const sTraitDesc kNullTraitDesc = { "NULL", 0 };

class cNullTrait : public cBaseTrait {
public:
    // Dromed.exe 0x004FB460
    cNullTrait() : cBaseTrait(kNullTraitDesc) {}

    virtual int PossessedBy(ObjID) { return FALSE; }
    virtual int IntrinsicTo(ObjID) { return FALSE; }
    virtual ObjID GetDonor(ObjID) { return OBJ_NULL; }
    // Dromed.exe 0x004FB4C0
    virtual IObjectQuery *GetAllDonors(ObjID) { return CreateEmptyObjectQuery(); }
    // Dromed.exe 0x004FB4D0
    virtual IObjectQuery *GetAllHeirs(ObjID, eObjConcreteness) { return CreateEmptyObjectQuery(); }
};

// Dromed.exe 0x004FB4E0
ITrait *CreateEmptyTrait()
{
    return new cNullTrait;
}
