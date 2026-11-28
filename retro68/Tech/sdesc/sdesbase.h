// Thief PPC: x:\prj\tech\libsrc\sdesc\sdesbase.h and sdestype.h: the
// structure descriptions (sdesc). A structure description names a
// structure (the key it is registered under, usually the property's or
// relation's type name) and lists its fields: name, type, size, offset,
// flags, a range and the names of an enum's values or a bitfield's bits.
// The property and link script services read and write a property's or
// link's data field by field through them (sdesparm.cpp).
//
// 1.37's field types are the 13 below (the to/from text tables at
// Dromed.exe 0x007A80F8 / 0x007A80C0 have 13 entries and a NULL); the
// later engine's Double, RGBA, Ang... do not exist yet.
//
// Port: the offsets are the ones of 1.37's x86 layout. The port keeps a
// property's or link's data in that layout with each field in the
// machine's byte order (DataOpsSwapLE swaps the little-endian file data
// field by field), so the descriptions apply unchanged; fields are read
// and written with memcpy (some, e.g. sKeyInfo's RegionMask at offset 1,
// are not aligned).
#ifndef SDESBASE_H
#define SDESBASE_H

#include <stddef.h>

#include "lg.h"

typedef ulong eFieldFlags;
typedef ulong eStructFlags;
typedef ulong eFieldType;

// sFieldDesc flags
enum {
    kFieldFlagNone = 0,
    kFieldFlagInvisible = 1 << 0,  // not shown in the editor
    kFieldFlagNotEdit = 1 << 1,    // not editable
    kFieldFlagIrrelevant = 1 << 2,
    kFieldFlagUIRanged = 1 << 3,   // min/max are a range
    kFieldFlagUIWrap = 1 << 4,
    kFieldFlagUnsigned = 1 << 5,   // read as unsigned
    kFieldFlagHex = 1 << 6         // shown in hex
};

// sStructDesc flags
enum {
    kStructFlagNone = 0,
    kStructFlagInvisible = 1 << 0,
    kStructFlagNotEdit = 1 << 1
};

// Field types (1.37)
enum {
    kFieldTypeInt,        // 0 signed integer of the field's size
    kFieldTypeBool,       // 1
    kFieldTypeShort,      // 2
    kFieldTypeBits,       // 3 bitmask: bit min + i is named data[i]
    kFieldTypeEnum,       // 4 value min + i is named data[i]
    kFieldTypeString,     // 5 char array of the field's size
    kFieldTypeStringPtr,  // 6 char *
    kFieldTypeVoidPtr,    // 7
    kFieldTypePoint,      // 8 two integers of half the size
    kFieldTypeVector,     // 9 mxs_vector
    kFieldTypeFloat,      // 10
    kFieldTypeFix,        // 11 16.16 fixed point
    kFieldTypeFixVec,     // 12 three fixes
    kFieldTypeCount
};

#ifndef __cplusplus
typedef struct sFieldDesc sFieldDesc;
typedef struct sStructDesc sStructDesc;
#endif

// 0x40 bytes in 1.37.
struct sFieldDesc {
    char name[32];
    eFieldType type;   // +0x20
    ulong size;        // +0x24
    ulong offset;      // +0x28
    eFieldFlags flags; // +0x2C
    int min;           // +0x30
    int max;           // +0x34
    ulong datasize;    // +0x38 names in data
    void *data;        // +0x3C const char *[datasize]
};

// 0x30 bytes in 1.37.
struct sStructDesc {
    char name[32];
    ulong size;          // +0x20
    eStructFlags flags;  // +0x24
    int nfields;         // +0x28
    sFieldDesc *fields;  // +0x2C
};

#define FieldSelect(type, field) (((type *)NULL)->field)
#define FieldSize(type, field) (sizeof(FieldSelect(type, field)))
#define FieldOffset(type, field) ((ulong)offsetof(type, field))
#define FieldLocation(type, field) FieldSize(type, field), FieldOffset(type, field)
#define FieldNames(names) sizeof(names) / sizeof(names[0]), sizeof(names) / sizeof(names[0]), (void *)names
#define FullFieldNames(names) 0, 0, FieldNames(names)

// A whole description; type is the registered name.
#define StructDescBuild(type, flags, fields) \
    { #type, sizeof(type), flags, sizeof(fields) / sizeof(fields[0]), fields }

#endif
