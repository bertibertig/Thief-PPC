// Thief PPC: x:\prj\tech\libsrc\sdesc\sdesc.h: fields of a described
// structure as integers and as text (sdesc.c).
#ifndef SDESC_H
#define SDESC_H

#include "sdesbase.h"

#ifdef __cplusplus
extern "C" {
#endif

// The field named name (case-insensitive, 32 characters), NULL if none.
const sFieldDesc *StructDescFindField(const sStructDesc *desc, const char *name);              // 0x00634B10
// A field's integer of size bytes (signed or not); 0 for other sizes.
long sd_cast_to_long(const void *val, ulong size, BOOL is_signed);                             // 0x00634B60
// The integer's low size bytes into the field.
void sd_stuff_from_long(void *val, long in, ulong size);                                       // 0x00634BD0
// The field (struc is the structure) as text into dest, or from text.
// FALSE for a NULL argument (desc is only checked).
BOOL StructFieldToString(const char *struc, const sStructDesc *desc, const sFieldDesc *field, char *dest); // 0x00635540
BOOL StructStringToField(char *struc, const sStructDesc *desc, const sFieldDesc *field, const char *src);  // 0x00635590
BOOL StructDescIsSimple(const sStructDesc *desc);                                              // 0x00635680

#ifdef __cplusplus
}
#endif

#endif
