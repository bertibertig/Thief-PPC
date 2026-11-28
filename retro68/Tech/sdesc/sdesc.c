// Thief PPC: x:\prj\tech\libsrc\sdesc\sdesc.c (Dromed.exe module
// sdesc.obj): a described structure's fields as integers and as text, by
// one handler pair per field type (tables 0x007A80C0 from text,
// 0x007A80F8 to text; the handlers are static, 0x00634BF0..0x006354F0).
//
// Reconstructed: StructDescFindField, sd_cast_to_long,
// sd_stuff_from_long, StructFieldToString, StructStringToField,
// StructDescIsSimple and the 13 types' handlers. Left out (no caller in
// the port): StructDumpStruct, the simple and full structure strings
// (StructTo/FromSimpleString, StructTo/FromFullString).
//
// Port: the integers are read and written in the machine's byte order
// with memcpy (see sdesbase.h). Deviations: an 8-byte or other odd-sized
// integer field gets the long in its first four bytes and zeros after it
// (1.37 copies the long's bytes and whatever follows it on the stack); a
// String field that fills its size is terminated in the text (1.37's
// strncpy leaves it open); an Enum value one past the last name is shown
// as a number (1.37 reads the name after the table).

#include "sdesc.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef void (*tFieldToString)(const sFieldDesc *field, const char *val, char *dest);
typedef void (*tStringToField)(const sFieldDesc *field, char *val, const char *src);

// Dromed.exe 0x00634B10
const sFieldDesc *StructDescFindField(const sStructDesc *desc, const char *name)
{
    int i;

    for (i = 0; i < desc->nfields; ++i) {
        if (strncasecmp(name, desc->fields[i].name, sizeof(desc->fields[i].name)) == 0)
            return &desc->fields[i];
    }
    return NULL;
}

// Dromed.exe 0x00634B60: by size, plus 4 when signed (so a signed 8-byte
// field reads as 0, an unsigned one as its first long).
long sd_cast_to_long(const void *val, ulong size, BOOL is_signed)
{
    uchar u8;
    ushort u16;
    signed char s8;
    short s16;
    long l;

    switch (is_signed ? size + 4 : size) {
    case 1:
        memcpy(&u8, val, 1);
        return u8;
    case 2:
        memcpy(&u16, val, 2);
        return u16;
    case 4:
    case 8:
        memcpy(&l, val, 4);
        return l;
    case 5:
        memcpy(&s8, val, 1);
        return s8;
    case 6:
        memcpy(&s16, val, 2);
        return s16;
    default:
        return 0;
    }
}

// Dromed.exe 0x00634BD0: the long's low size bytes (port: see above).
void sd_stuff_from_long(void *val, long in, ulong size)
{
    uchar u8;
    ushort u16;

    switch (size) {
    case 0:
        break;
    case 1:
        u8 = (uchar)in;
        memcpy(val, &u8, 1);
        break;
    case 2:
        u16 = (ushort)in;
        memcpy(val, &u16, 2);
        break;
    case 3:
        // The low three bytes in the machine's order.
        u16 = (ushort)in;
        u8 = (uchar)(in >> 16);
#if defined(__BIG_ENDIAN__) || (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
        memcpy(val, &u8, 1);
        memcpy((char *)val + 1, &u16, 2);
#else
        memcpy(val, &u16, 2);
        memcpy((char *)val + 2, &u8, 1);
#endif
        break;
    default:
        memset(val, 0, size);
        memcpy(val, &in, 4);
        break;
    }
}

static BOOL IsSigned(const sFieldDesc *field)
{
    return (field->flags & kFieldFlagUnsigned) == 0;
}

static void LongToString(long value, char *dest, int radix)
{
    if (radix == 16)
        sprintf(dest, "%lx", (unsigned long)value);
    else
        sprintf(dest, "%ld", value);
}

// ltoa(value, dest, 2) of an unsigned value.
static void LongToBinary(unsigned long value, char *dest)
{
    char digits[33];
    int n = 0;

    do {
        digits[n++] = (char)('0' + (value & 1));
        value >>= 1;
    } while (value != 0);
    while (n > 0)
        *dest++ = digits[--n];
    *dest = '\0';
}

// ---------------------------------------------------------------- Int, Short

// Dromed.exe 0x00634BF0: decimal, or hex for kFieldFlagHex.
static void IntFromString(const sFieldDesc *field, char *val, const char *src)
{
    sd_stuff_from_long(val, strtol(src, NULL, (field->flags & kFieldFlagHex) ? 16 : 10), field->size);
}

// Dromed.exe 0x00634C30
static void IntToString(const sFieldDesc *field, const char *val, char *dest)
{
    LongToString(sd_cast_to_long(val, field->size, IsSigned(field)), dest,
                 (field->flags & kFieldFlagHex) ? 16 : 10);
}

// ---------------------------------------------------------------- Bool

// Dromed.exe 0x007A8230 / 0x007A8248
static const char *const kTrueWords[] = { "t", "y", "true", "yes", "on", NULL };
static const char *const kFalseWords[] = { "f", "n", "false", "no", "off", NULL };

// Dromed.exe 0x00634C80: the text starts with a true or false word, else
// it is read as an integer.
static void BoolFromString(const sFieldDesc *field, char *val, const char *src)
{
    int i;

    for (i = 0; kTrueWords[i] != NULL; ++i) {
        if (strncasecmp(src, kTrueWords[i], strlen(kTrueWords[i])) == 0) {
            sd_stuff_from_long(val, 1, field->size);
            return;
        }
    }
    for (i = 0; kFalseWords[i] != NULL; ++i) {
        if (strncasecmp(src, kFalseWords[i], strlen(kFalseWords[i])) == 0) {
            sd_stuff_from_long(val, 0, field->size);
            return;
        }
    }
    IntFromString(field, val, src);
}

// Dromed.exe 0x00634D40
static void BoolToString(const sFieldDesc *field, const char *val, char *dest)
{
    sprintf(dest, "%s", sd_cast_to_long(val, field->size, FALSE) != 0 ? "TRUE" : "FALSE");
}

// ---------------------------------------------------------------- Bits

// Dromed.exe 0x00634D80: without names a binary number; with names a
// comma list of them (exact names, leading blanks skipped), each setting
// bit min + its index.
static void BitsFromString(const sFieldDesc *field, char *val, const char *src)
{
    const char *const *names = (const char *const *)field->data;
    unsigned long bits = 0;
    const char *end;
    size_t length;
    ulong i;

    if (field->datasize == 0) {
        bits = strtol(src, NULL, 2);
    } else {
        while (isspace((uchar)*src))
            ++src;
        while (*src != '\0') {
            end = strchr(src, ',');
            if (end == NULL)
                end = src + strlen(src);
            length = (size_t)(end - src);
            for (i = 0; i < field->datasize; ++i) {
                if (strlen(names[i]) == length && strncmp(src, names[i], length) == 0) {
                    bits |= 1UL << ((field->min + i) & 31);
                    break;
                }
            }
            if (*end == '\0')
                break;
            src = end + 1;
            while (isspace((uchar)*src))
                ++src;
        }
    }
    sd_stuff_from_long(val, (long)bits, field->size);
}

// Dromed.exe 0x00634F10: hex as an integer; without names binary (only
// the low max bits when max is set); with names the set bits' names
// joined by ", ", "[None]" for none.
static void BitsToString(const sFieldDesc *field, const char *val, char *dest)
{
    const char *const *names = (const char *const *)field->data;
    unsigned long bits;
    BOOL any = FALSE;
    ulong i;

    if (field->flags & kFieldFlagHex) {
        IntToString(field, val, dest);
        return;
    }
    bits = (unsigned long)sd_cast_to_long(val, field->size, FALSE);
    if (field->datasize == 0) {
        if (field->max != 0)
            bits &= (1UL << (field->max & 31)) - 1;
        LongToBinary(bits, dest);
        return;
    }
    *dest = '\0';
    for (i = 0; i < field->datasize; ++i) {
        if (bits & (1UL << ((i + field->min) & 31))) {
            if (any)
                strcat(dest, ", ");
            strcat(dest, names[i]);
            any = TRUE;
        }
    }
    if (!any)
        strcpy(dest, "[None]");
}

// ---------------------------------------------------------------- Enum

// Dromed.exe 0x00635070: a name (case-insensitive) gives min + its
// index; else the integer clamped to min..max.
static void EnumFromString(const sFieldDesc *field, char *val, const char *src)
{
    const char *const *names = (const char *const *)field->data;
    long value;
    ulong i;

    for (i = 0; i < field->datasize; ++i) {
        if (strcasecmp(src, names[i]) == 0) {
            sd_stuff_from_long(val, (long)(i + field->min), field->size);
            return;
        }
    }
    IntFromString(field, val, src);
    value = sd_cast_to_long(val, field->size, TRUE);
    if (value > field->max)
        value = field->max;
    if (value < field->min)
        value = field->min;
    sd_stuff_from_long(val, value, field->size);
}

// Dromed.exe 0x00635120: the value clamped to min..max, its name, or the
// integer past the names (port: see above).
static void EnumToString(const sFieldDesc *field, const char *val, char *dest)
{
    const char *const *names = (const char *const *)field->data;
    long value = sd_cast_to_long(val, field->size, IsSigned(field));

    if ((value < field->max ? value : field->max) < field->min)
        value = field->min;
    else if (value >= field->max)
        value = field->max;
    if ((ulong)(value - field->min) >= field->datasize) {
        IntToString(field, val, dest);
        return;
    }
    strcpy(dest, names[value - field->min]);
}

// ---------------------------------------------------------------- strings

// Dromed.exe 0x006351B0
static void StringFromString(const sFieldDesc *field, char *val, const char *src)
{
    strncpy(val, src, field->size);
    val[field->size - 1] = '\0';
}

// Dromed.exe 0x006351E0 (port: terminated)
static void StringToString(const sFieldDesc *field, const char *val, char *dest)
{
    strncpy(dest, val, field->size);
    dest[field->size] = '\0';
}

// Dromed.exe 0x00635200: into the buffer the field points to.
static void StringPtrFromString(const sFieldDesc *field, char *val, const char *src)
{
    char *str;

    memcpy(&str, val, sizeof(str));
    strcpy(str, src);
}

// Dromed.exe 0x00635230
static void StringPtrToString(const sFieldDesc *field, const char *val, char *dest)
{
    const char *str;

    memcpy(&str, val, sizeof(str));
    strcpy(dest, str);
}

// Dromed.exe 0x00635260
static void VoidPtrFromString(const sFieldDesc *field, char *val, const char *src)
{
    void *ptr = NULL;

    sscanf(src, "%p", &ptr);
    memcpy(val, &ptr, sizeof(ptr));
}

// Dromed.exe 0x00635280
static void VoidPtrToString(const sFieldDesc *field, const char *val, char *dest)
{
    void *ptr;

    memcpy(&ptr, val, sizeof(ptr));
    sprintf(dest, "%p", ptr);
}

// ---------------------------------------------------------------- Point

// Dromed.exe 0x006352A0: two integers of half the size, "x, y".
static void PointFromString(const sFieldDesc *field, char *val, const char *src)
{
    sFieldDesc half = *field;
    const char *comma;

    half.size >>= 1;
    IntFromString(&half, val, src);
    comma = strchr(src, ',');
    if (comma != NULL)
        IntFromString(&half, val + half.size, comma + 1);
}

// Dromed.exe 0x00635300
static void PointToString(const sFieldDesc *field, const char *val, char *dest)
{
    sFieldDesc half = *field;

    half.size >>= 1;
    IntToString(&half, val, dest);
    strcat(dest, ", ");
    IntToString(&half, val + half.size, dest + strlen(dest));
}

// ---------------------------------------------------------------- floats

// Dromed.exe 0x00635380
static void VectorFromString(const sFieldDesc *field, char *val, const char *src)
{
    float v[3];

    memcpy(v, val, sizeof(v));
    sscanf(src, "%f, %f, %f", &v[0], &v[1], &v[2]);
    memcpy(val, v, sizeof(v));
}

// Dromed.exe 0x006353A0
static void VectorToString(const sFieldDesc *field, const char *val, char *dest)
{
    float v[3];

    memcpy(v, val, sizeof(v));
    sprintf(dest, "%0.2f, %0.2f, %0.2f", (double)v[0], (double)v[1], (double)v[2]);
}

// Dromed.exe 0x006353E0
static void FloatFromString(const sFieldDesc *field, char *val, const char *src)
{
    float f;

    memcpy(&f, val, sizeof(f));
    sscanf(src, "%f", &f);
    memcpy(val, &f, sizeof(f));
}

// Dromed.exe 0x00635400
static void FloatToString(const sFieldDesc *field, const char *val, char *dest)
{
    float f;

    memcpy(&f, val, sizeof(f));
    sprintf(dest, "%0.2f", (double)f);
}

// Dromed.exe 0x00635420: the number times 65536, truncated.
static void FixFromString(const sFieldDesc *field, char *val, const char *src)
{
    float f = 0.0f;
    long fix;

    sscanf(src, "%f", &f);
    fix = (long)(f * 65536.0);
    memcpy(val, &fix, sizeof(fix));
}

// Dromed.exe 0x00635450
static void FixToString(const sFieldDesc *field, const char *val, char *dest)
{
    long fix;

    memcpy(&fix, val, sizeof(fix));
    sprintf(dest, "%0.2f", (double)((float)fix * (1.0f / 65536.0f)));
}

// Dromed.exe 0x00635480
static void FixVecFromString(const sFieldDesc *field, char *val, const char *src)
{
    float f[3] = { 0.0f, 0.0f, 0.0f };
    long fix[3];
    int i;

    sscanf(src, "%f %f %f", &f[0], &f[1], &f[2]);
    for (i = 0; i < 3; ++i)
        fix[i] = (long)(f[i] * 65536.0);
    memcpy(val, fix, sizeof(fix));
}

// Dromed.exe 0x006354F0
static void FixVecToString(const sFieldDesc *field, const char *val, char *dest)
{
    long fix[3];

    memcpy(fix, val, sizeof(fix));
    sprintf(dest, "%0.2f %0.2f %0.2f", (double)((float)fix[0] * (1.0f / 65536.0f)),
            (double)((float)fix[1] * (1.0f / 65536.0f)), (double)((float)fix[2] * (1.0f / 65536.0f)));
}

// Dromed.exe 0x007A80F8
static const tFieldToString kToString[kFieldTypeCount] = {
    IntToString, BoolToString, IntToString, BitsToString, EnumToString, StringToString, StringPtrToString,
    VoidPtrToString, PointToString, VectorToString, FloatToString, FixToString, FixVecToString,
};

// Dromed.exe 0x007A80C0
static const tStringToField kFromString[kFieldTypeCount] = {
    IntFromString, BoolFromString, IntFromString, BitsFromString, EnumFromString, StringFromString,
    StringPtrFromString, VoidPtrFromString, PointFromString, VectorFromString, FloatFromString, FixFromString,
    FixVecFromString,
};

// Dromed.exe 0x00635540 (port: an unknown type is FALSE)
BOOL StructFieldToString(const char *struc, const sStructDesc *desc, const sFieldDesc *field, char *dest)
{
    if (field == NULL || desc == NULL || struc == NULL || dest == NULL || field->type >= kFieldTypeCount)
        return FALSE;
    kToString[field->type](field, struc + field->offset, dest);
    return TRUE;
}

// Dromed.exe 0x00635590 (port: an unknown type is FALSE)
BOOL StructStringToField(char *struc, const sStructDesc *desc, const sFieldDesc *field, const char *src)
{
    if (field == NULL || desc == NULL || struc == NULL || src == NULL || field->type >= kFieldTypeCount)
        return FALSE;
    kFromString[field->type](field, struc + field->offset, src);
    return TRUE;
}

// Dromed.exe 0x00635680
BOOL StructDescIsSimple(const sStructDesc *desc)
{
    return desc->nfields <= 1;
}
