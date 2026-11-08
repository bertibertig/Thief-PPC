// Thief PPC host test: the config library (Tech/config, Tech/dstruct/hash,
// Tech/lg/hashfns) against the behaviour read from Dromed.exe: DOS text
// files with comments, priorities, value lists, the command line and
// config_write_file. Runs in a scratch folder (paths are Windows paths
// below THIEF_ROOT, as in the port).
//
//   tools/host_run.sh --build-only
//   g++ -m32 -g -std=gnu++98 -iquote retro68/Tech/config -iquote retro68/Tech/lg \
//       -iquote retro68/Tech/dstruct -iquote retro68/Platform \
//       -idirafter retro68/Platform/win32-include tests/host/config_test.cpp \
//       .host-out/obj/Tech_config_config.c.o .host-out/obj/Tech_config_cfg.c.o \
//       .host-out/obj/Tech_dstruct_hash.c.o .host-out/obj/Tech_lg_hashfns.cpp.o \
//       .host-out/obj/Platform_win32_file.c.o .host-out/obj/Platform_thief_trace.c.o \
//       .host-out/obj/Platform_win32_ini.c.o .host-out/obj/Platform_win32_mapping.c.o \
//       -o config_test
//   THIEF_ROOT=$(mktemp -d) ./config_test

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfg.h"
#include "config.h"

#include <stdarg.h>

// The platform log (host.c / sdl.c in the game).
extern "C" void ThiefLog(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    printf("\n");
}

extern "C" void ThiefLogAlways(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    printf("\n");
}

static int s_nFailures;

#define CHECK(cond)                                                   \
    do {                                                              \
        if (!(cond)) {                                                \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
            ++s_nFailures;                                            \
        }                                                             \
    } while (0)

static void WriteText(const char *name, const char *text)
{
    char path[512];
    FILE *file;

    snprintf(path, sizeof(path), "%s/%s", getenv("THIEF_ROOT"), name);
    file = fopen(path, "wb");
    fputs(text, file);
    fclose(file);
}

static void ReadText(const char *name, char *text, size_t size)
{
    char path[512];
    FILE *file;
    size_t length;

    snprintf(path, sizeof(path), "%s/%s", getenv("THIEF_ROOT"), name);
    file = fopen(path, "rb");
    length = file ? fread(text, 1, size - 1, file) : 0;
    text[length] = 0;
    if (file)
        fclose(file);
}

static bool Raw(const char *var, const char *expected)
{
    char value[80];

    if (!config_get_raw(var, value, sizeof(value)))
        return expected == NULL;
    return expected != NULL && strcmp(value, expected) == 0;
}

static uint HighPriority(char *var)
{
    return CONFIG_DFT_HI_PRI;
}

static int s_nIterated;

static bool CountVar(char *var)
{
    ++s_nIterated;
    return FALSE;
}

static bool SameFileOnly(char *filename, char *var)
{
    return config_write_to_same_file(filename, var);
}

int main()
{
    char text[2048], origin[64];
    int ints[8], count, i, number;
    float floats[4];
    char *words[4];

    if (getenv("THIEF_ROOT") == NULL) {
        printf("set THIEF_ROOT to a scratch folder\n");
        return 2;
    }
    CHECK(config_init() == OK);
    CHECK(config_init() == ERR_NOEFFECT);

    WriteText("a.cfg", "; comment line\r\n"
                       "game dark\r\n"
                       "Screen_Size  640 480 ; trailing comment\r\n"
                       "\r\n"
                       "list 1,2, 3 ,4\r\n"
                       "floats 0.5 -1.25\r\n"
                       "flag\r\n"
                       "words alpha beta\r\n");
    CHECK(config_read_file("a.cfg", HighPriority) == OK);
    CHECK(config_read_file("missing.cfg", NULL) == ERR_FOPEN);
    CHECK(Raw("game", "dark"));
    CHECK(Raw("GAME", "dark"));                     // case-insensitive names
    CHECK(Raw("screen_size", "640 480 "));          // value keeps the space before ';'
    CHECK(Raw("flag", ""));                         // defined, empty
    CHECK(config_is_defined("flag"));
    CHECK(!config_is_defined("nothing"));

    count = 2;
    CHECK(config_get_value("screen_size", CONFIG_INT_TYPE, ints, &count));
    CHECK(count == 2 && ints[0] == 640 && ints[1] == 480);
    count = 8;
    CHECK(config_get_value("list", CONFIG_INT_TYPE, ints, &count));
    // " ," is two separators: the original reads an empty token (0) there.
    CHECK(count == 5 && ints[0] == 1 && ints[1] == 2 && ints[2] == 3 && ints[3] == 0 &&
          ints[4] == 4);
    count = 0;                                      // "all" reads nothing (original)
    CHECK(config_get_value("list", CONFIG_INT_TYPE, ints, &count) && count == 0);
    count = 4;
    CHECK(config_get_value("floats", CONFIG_FLOAT_TYPE, floats, &count));
    CHECK(count == 2 && floats[0] == 0.5f && floats[1] == -1.25f);
    count = 4;
    CHECK(config_get_value("words", CONFIG_STRING_TYPE, words, &count));
    CHECK(count == 2 && strcmp(words[0], "alpha") == 0 && strcmp(words[1], "beta") == 0);
    for (i = 0; i < count; ++i)
        free(words[i]);
    CHECK(config_get_int("screen_size", &number) && number == 640);
    CHECK(!config_get_int("flag", &number));         // no token

    CHECK(config_get_origin("game", origin, sizeof(origin)) == OK && strcmp(origin, "a.cfg") == 0);
    CHECK(config_get_origin("nothing", origin, sizeof(origin)) == ERR_NOEFFECT);

    // Priorities: config_load (0xFFFFFFFE) overrides 6; a NULL readfunc
    // (1) does not override 6.
    WriteText("b.cfg", "game shock\nlist 9\n");
    CHECK(config_read_file("b.cfg", NULL) == OK);
    CHECK(Raw("game", "dark"));
    CHECK(config_load("b.cfg") == OK);
    CHECK(Raw("game", "shock"));
    CHECK(config_get_origin("game", origin, sizeof(origin)) == OK && strcmp(origin, "b.cfg") == 0);

    // Values set at run time: default priority 3, no file of origin.
    CHECK(config_set_int("number", 42) == OK);
    CHECK(Raw("number", "42"));
    CHECK(config_get_origin("number", origin, sizeof(origin)) == OK && origin[0] == 0);
    ints[0] = 7;
    ints[1] = -8;
    CHECK(config_set_value("pair", CONFIG_INT_TYPE, ints, 2) == OK);
    CHECK(Raw("pair", "7 -8"));
    CHECK(config_set_string("name", "garrett") == OK);
    CHECK(Raw("name", "garrett"));
    CHECK(config_unset("name") == OK);
    CHECK(!config_is_defined("name"));
    CHECK(config_unset("name") == (errtype)-1);

    // Command line: name=value, name: value, +name, -name, empty value unsets.
    {
        const char *argv[] = { "", "mode=fast", "depth:16", "+cheats", "-flag", "number=", "junk" };

        CHECK(config_parse_commandline(7, argv, NULL) == OK);
        CHECK(Raw("mode", "fast"));
        CHECK(Raw("depth", "16"));
        CHECK(Raw("cheats", ""));
        CHECK(!config_is_defined("flag"));
        CHECK(!config_is_defined("number"));
        CHECK(!config_is_defined("junk"));
    }

    s_nIterated = 0;
    config_get_raw_all(CountVar, text, 80);
    CHECK(s_nIterated == 9);  // game screen_size list floats words pair mode depth cheats

    // Many variables: the table grows (prime sizes) and keeps them all.
    for (i = 0; i < 500; ++i) {
        char name[16];

        sprintf(name, "var%d", i);
        config_set_int(name, i);
    }
    for (i = 0; i < 500; ++i) {
        char name[16];

        sprintf(name, "VAR%d", i);
        CHECK(config_get_int(name, &number) && number == i);
    }
    for (i = 0; i < 500; ++i) {
        char name[16];

        sprintf(name, "var%d", i);
        config_unset(name);
    }

    // config_write_file: the old lines stay (comments, unknown and
    // command line variables untouched), known values are replaced, the
    // writable new ones appended; the file is DOS text.
    WriteText("w.cfg", "; header\r\nlist 1\r\nunknown 5 ; keep\r\nmode slow\r\n");
    config_read_file("w.cfg", HighPriority);
    ints[0] = 11;
    config_set_value("list", CONFIG_INT_TYPE, ints, 1);
    config_unset("unknown");
    CHECK(config_write_file("w.cfg", SameFileOnly) == OK);
    ReadText("w.cfg", text, sizeof(text));
    CHECK(strcmp(text, "; header\r\nlist 11\r\nunknown 5 ; keep\r\nmode slow\r\n") == 0);
    if (strcmp(text, "; header\r\nlist 11\r\nunknown 5 ; keep\r\nmode slow\r\n") != 0)
        printf("w.cfg:\n%s\n", text);
    CHECK(Raw("list", "11"));  // table restored after the write
    CHECK(Raw("game", "shock"));

    CHECK(config_write_file("new.cfg", NULL) == OK);
    ReadText("new.cfg", text, sizeof(text));
    CHECK(strstr(text, "game shock\r\n") != NULL);
    CHECK(strstr(text, "pair 7 -8\r\n") != NULL);
    CHECK(strstr(text, "mode") == NULL);  // command line: never written

    CHECK(config_shutdown() == ERR_NOEFFECT);
    CHECK(config_shutdown() == OK);
    printf("%s (%d failures)\n", s_nFailures ? "FAIL" : "PASS", s_nFailures);
    return s_nFailures != 0;
}
