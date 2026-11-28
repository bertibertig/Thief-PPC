// Thief PPC: src\physics\collide.cpp (Dromed.exe module collide.obj): the
// two objects' collision types in one word (CollideTest). The collision
// events (CollideEvent: the act/react stimuli, sounds, destruction on
// impact) are left out with the act/react system.

#include "phmod.h"

// Dromed.exe 0x004FCA70: the first object's type in the low word
// (CF_US_SHF), the second's in the high one (CF_THEM_SHF).
int CollideTest(ObjID obj1, ObjID obj2)
{
    int type1, type2;

    if (!ObjGetCollisionType(obj1, &type1))
        type1 = 0;
    if (!ObjGetCollisionType(obj2, &type2))
        return type1;
    return (type2 << CF_THEM_SHF) | (type1 << CF_US_SHF);
}
