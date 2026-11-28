// Thief PPC: src\sdesparm.h: a described structure's field as a script
// multiparm and back (sdesparm.cpp).
#ifndef SDESPARM_H
#define SDESPARM_H

#include "multparm.h"
#include "sdesbase.h"

// The field of the structure at buf as a parm: the integral types as an
// int (Bool as 0/1), Vector and Float as theirs, the others as their text.
cMultiParm GetParmFromField(const sFieldDesc *field, void *buf);                             // 0x004CC970
// The parm into the field (the reverse; text through the type's parser).
void SetFieldFromParm(const sFieldDesc *field, void *buf, const cMultiParm &val);           // 0x004CCBA0
// The first nparms fields from the parms in order.
void FillStructFromParams(const sStructDesc *sdesc, void *struc, cMultiParm **parms, int nparms); // 0x004CCDA0

#endif
