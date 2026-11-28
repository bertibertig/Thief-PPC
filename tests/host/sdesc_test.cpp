// Thief PPC host test: the structure descriptions' field conversions
// (Tech/sdesc/sdesc.c) on the descriptions the training scripts use
// (sKeyInfo: lockprop's KeyInfoInit, Label: the ScriptParams link data),
// and the string resource parser (Tech/namedres/resstr.cpp) on text with
// the .str format's cases (re/formats/str.md); with a file argument also
// on a real table (e.g. PLAYHINT.STR extracted from strings.crf into the
// scratch directory; never into the repository).
//
//   tools/host_run.sh --build-only
//   O=.host-out/obj
//   g++ -m32 -g -std=gnu++98 -iquote retro68/Tech/sdesc -iquote retro68/Tech/namedres
//       -iquote retro68/Tech/cpptools -iquote retro68/Tech/lg -iquote retro68/Tech/comtools
//       -iquote retro68/Platform -idirafter retro68/Platform/win32-include tests/host/sdesc_test.cpp
//       $O/Tech_sdesc_sdesc.c.o $O/Tech_namedres_resstr.cpp.o $O/Tech_cpptools_*.o
//       $O/Tech_lg_hashfns.cpp.o $O/Tech_lg_lglog.cpp.o $O/Tech_lg_lgassert.cpp.o
//       $O/Platform_msvc_qsort.c.o -o sdesc_test   (one command)
//   ./sdesc_test [table.str]

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "resstr.h"
#include "sdesc.h"

static int g_nFailed;

// The platform's log (lgassert's CriticalMsg writes there).
extern "C" void ThiefLogAlways(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    printf("\n");
}

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
            ++g_nFailed;                                                  \
        }                                                                 \
    } while (0)

static sFieldDesc gKeyInfoFields[] = {
    { "MasterBit", kFieldTypeBool, 1, 0, kFieldFlagNone, 0, 0, 0, NULL },
    { "RegionMask", kFieldTypeBits, 2, 1, kFieldFlagUnsigned, 0, 0, 0, NULL },
    { "LockID", kFieldTypeInt, 1, 3, kFieldFlagUnsigned, 0, 0, 0, NULL },
};
static sStructDesc gKeyInfoDesc = { "sKeyInfo", 4, kStructFlagNone, 3, gKeyInfoFields };

static sFieldDesc gLabelField = { "", kFieldTypeString, 16, 0, kFieldFlagNone, 0, 0, 0, NULL };
static sStructDesc gLabelDesc = { "Label", 16, kStructFlagNone, 1, &gLabelField };

static void TestKeyInfo()
{
    unsigned char key[4] = { 1, 0x05, 0x00, 7 };
    const sFieldDesc *f;
    char text[256];

    CHECK(StructDescFindField(&gKeyInfoDesc, "regionmask") == &gKeyInfoFields[1]);
    CHECK(StructDescFindField(&gKeyInfoDesc, "Nope") == NULL);
    f = StructDescFindField(&gKeyInfoDesc, "MasterBit");
    CHECK(sd_cast_to_long(key + f->offset, f->size, FALSE) == 1);
    f = StructDescFindField(&gKeyInfoDesc, "LockID");
    CHECK(sd_cast_to_long(key + f->offset, f->size, FALSE) == 7);
    // RegionMask is a 16-bit field in the x86 (little-endian) byte order
    // of the block, read in the host's order by memcpy: 5 on the x86.
    f = StructDescFindField(&gKeyInfoDesc, "RegionMask");
    sd_stuff_from_long(key + f->offset, 0, f->size);
    CHECK(key[1] == 0 && key[2] == 0 && key[0] == 1 && key[3] == 7);
    sd_stuff_from_long(key + f->offset, 0x0102, f->size);
    CHECK(sd_cast_to_long(key + f->offset, f->size, FALSE) == 0x0102);
    sd_stuff_from_long(key + 3, -1, 1);
    CHECK(sd_cast_to_long(key + 3, 1, FALSE) == 255);
    CHECK(sd_cast_to_long(key + 3, 1, TRUE) == -1);

    CHECK(StructFieldToString((const char *)key, &gKeyInfoDesc, &gKeyInfoFields[0], text));
    CHECK(strcmp(text, "TRUE") == 0);
    CHECK(StructStringToField((char *)key, &gKeyInfoDesc, &gKeyInfoFields[0], "false"));
    CHECK(key[0] == 0);
    CHECK(StructStringToField((char *)key, &gKeyInfoDesc, &gKeyInfoFields[0], "yes"));
    CHECK(key[0] == 1);
    CHECK(StructStringToField((char *)key, &gKeyInfoDesc, &gKeyInfoFields[2], "42"));
    CHECK(key[3] == 42);
    CHECK(StructFieldToString((const char *)key, &gKeyInfoDesc, &gKeyInfoFields[2], text));
    CHECK(strcmp(text, "42") == 0);
    CHECK(!StructDescIsSimple(&gKeyInfoDesc));
}

static void TestLabel()
{
    char label[16];
    char text[256];

    memset(label, 0, sizeof(label));
    CHECK(StructDescIsSimple(&gLabelDesc));
    CHECK(StructStringToField(label, &gLabelDesc, &gLabelField, "Coordinator"));
    CHECK(strcmp(label, "Coordinator") == 0);
    CHECK(StructFieldToString(label, &gLabelDesc, &gLabelField, text));
    CHECK(strcmp(text, "Coordinator") == 0);
}

static void TestStrParser()
{
    static const char kText[] =
        "// a comment line\r\n"
        "first: \"one\"\r\n"
        "/* block\n comment */ second : \"two\\nlines\\tand \\\"quote\\\"\"\n"
        "Third_3: \"con\\\n"
        "tinued\"\n"
        "notquoted: 12\n"
        "garbage line without colon\n"
        "toolong_aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa: \"x\"\n"
        "first: \"replaced\"\n"
        "cut: \"never closed";
    cStringResource res;
    char buf[8];

    res.Parse(kText, (long)strlen(kText));
    CHECK(res.Count() == 3);
    CHECK(res.StringLock("FIRST") != NULL && strcmp(res.StringLock("FIRST"), "replaced") == 0);
    CHECK(res.StringLock("second") != NULL && strcmp(res.StringLock("second"), "two\nlines\tand \"quote\"") == 0);
    CHECK(res.StringLock("third_3") != NULL && strcmp(res.StringLock("third_3"), "continued") == 0);
    CHECK(res.StringLock("notquoted") == NULL);
    CHECK(res.StringLock("cut") == NULL);
    CHECK(res.StringExtract("second", buf, sizeof(buf)) && strcmp(buf, "two\nlin") == 0);
    CHECK(!res.StringExtract("none", buf, sizeof(buf)) && buf[0] == '\0');
}

static void TestStrFile(const char *path)
{
    FILE *f = fopen(path, "rb");
    cStringResource res;
    char *text;
    long size;

    if (f == NULL) {
        printf("FAIL cannot open %s\n", path);
        ++g_nFailed;
        return;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    text = (char *)malloc(size);
    CHECK(fread(text, 1, size, f) == (size_t)size);
    fclose(f);
    res.Parse(text, size);
    free(text);
    printf("%s: %d strings\n", path, res.Count());
    CHECK(res.Count() > 0);
}

int main(int argc, char **argv)
{
    TestKeyInfo();
    TestLabel();
    TestStrParser();
    if (argc > 1)
        TestStrFile(argv[1]);
    printf(g_nFailed ? "sdesc_test: %d failed\n" : "sdesc_test: all passed\n", g_nFailed);
    return g_nFailed != 0;
}
