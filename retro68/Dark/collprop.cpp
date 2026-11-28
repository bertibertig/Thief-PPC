// Thief PPC: src\physics\collprop.cpp (Dromed.exe module collprop.obj),
// the "CollisionType" property: what a collision does to the object
// (COLLISION_* bits, phmod.h), an integral property of the structure
// "CollType" (one bit field).

#include "phmod.h"

#include "appagg.h"
#include "propface.h"
#include "sdestool.h"
#include "thief_platform.h"

// Dromed.exe 0x006D50F8
static const sPropertyDesc kCollisionTypeDesc = { "CollisionType", (ePropertyFlags)0x10, NULL, 0, 0,
                                                  { NULL, NULL, NULL }, 0 };

// Dromed.exe 0x006D51B0
static const sPropertyTypeDesc kCollTypeType = { "CollType", sizeof(int) };

// Dromed.exe 0x006D5180: the bits' names, the field and the structure.
static const char *kCollTypeNames[] = { "Bounce",    "Destroy on Impact", "Slay on Impact", "No Collision Sound",
                                        "No Result", "Full Collision Sound" };
static sFieldDesc kCollTypeFields[] = {
    { "", kFieldTypeBits, 4, 0, kFieldFlagUnsigned, 0, 6, 6, (void *)kCollTypeNames },
};
static sStructDesc kCollTypeSdesc = { "CollType", sizeof(int), kStructFlagNone, 1, kCollTypeFields };

static IIntProperty *s_pCollisionTypeProp; // 0x007E0D28

// Dromed.exe 0x004FCAC0
void CollisionTypePropInit(void)
{
    StructDescRegister(&kCollTypeSdesc);
    s_pCollisionTypeProp = CreateIntegralProperty(&kCollisionTypeDesc, &kCollTypeType, kPropertyImplHash);
}

// CollisionTypePropTerm (collprop.cpp)
void CollisionTypePropTerm(void)
{
    SafeRelease(s_pCollisionTypeProp);
}

// Dromed.exe 0x004FCB00: the object's collision type, COLLISION_BOUNCE
// for an object without one; always TRUE.
int ObjGetCollisionType(ObjID obj, int *type)
{
    if (s_pCollisionTypeProp == NULL || !s_pCollisionTypeProp->Get(obj, type))
        *type = COLLISION_BOUNCE;
    return TRUE;
}
