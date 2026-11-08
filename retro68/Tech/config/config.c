// Thief PPC: x:\prj\tech\libsrc\config\config.c.
//
// Port notes: config files are DOS text (CR LF). The original reads them
// in text mode, so a line never ends in CR; here the CR is stripped by
// hand and written back as CR LF. config_write_file uses stdio instead of
// the low-level _open/_read/_write; the files are the same.

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "hash.h"
#include "hashfns.h"
#include "thief_crt.h"
#include "win32.h"

#define VALUE_LEN 80
#define INITIAL_TBLSIZE 10

// The file a variable was read from, shared by its variables.
typedef struct _filename_rec {
    int refs;
    char name[1];
} filename_rec;

typedef struct _config_elem {
    char name[VARNAME_LEN + 1];
    char value[VALUE_LEN];
    uint priority;
    filename_rec *origin;
} config_elem;

typedef struct _write_iter_data {
    FILE *file;
    char *filename;
    writefunc write;
} write_iter_data;

typedef struct _raw_all_data {
    char *buf;
    int bufsize;
    ConfigIterFunc func;
} raw_all_data;

uint config_default_priority = CONFIG_DFT_LO_PRI;
bool config_default_writability = FALSE;

static Hashtable config_table;
static int config_init_count;
static bool config_write_ok;
static config_write_spec *config_writable_table;
static const char *config_assign_chars = "=:";
static char config_empty_value[1];

static bool IsSpace(char c)
{
    return isspace((unsigned char)c) != 0;
}

// Dromed.exe 0x005F0960
static filename_rec *alloc_filename_rec(const char *name)
{
    filename_rec *rec = (filename_rec *)malloc(sizeof(int) + strlen(name) + 1);

    if (rec == NULL)
        return NULL;
    strcpy(rec->name, name);
    rec->refs = 1;
    return rec;
}

// Dromed.exe 0x005F09C0
static void ref_filename_rec(filename_rec *rec)
{
    ++rec->refs;
}

// Dromed.exe 0x005F09D0
static void free_filename_rec(filename_rec *rec)
{
    if (--rec->refs == 0)
        free(rec);
}

// Dromed.exe 0x005F09F0: a line without its line end (CR LF in the port).
static char *fdgets(FILE *file, char *buf, int size)
{
    char *p = buf;
    int c;

    while (p < buf + size - 1 && (c = fgetc(file)) != EOF && c != '\n')
        if (c != '\r')
            *p++ = (char)c;
    *p = 0;
    return buf;
}

// Dromed.exe 0x005F0A40
static int config_hashfunc(void *elem)
{
    return (int)HashStringCaseless(((config_elem *)elem)->name);
}

// Dromed.exe 0x005F0A50
static int config_equfunc(void *elem1, void *elem2)
{
    return config_compare(((config_elem *)elem1)->name, ((config_elem *)elem2)->name);
}

// Dromed.exe 0x005F0A70
int config_compare(const char *var1, const char *var2)
{
    return _strnicmp(var1, var2, VARNAME_LEN);
}

static config_elem *Lookup(const char *varname, config_elem *key)
{
    void *found;

    strncpy(key->name, varname, VARNAME_LEN + 1);
    key->name[VARNAME_LEN] = 0;
    hash_lookup(&config_table, key, &found);
    return (config_elem *)found;
}

// Dromed.exe 0x005F0A90: set a value that comes from no file; the
// priority only ever rises.
static errtype config_set_raw_value(const char *varname, const char *value, uint priority)
{
    config_elem key, *found;

    if (varname == NULL)
        return ERR_NULL;
    found = Lookup(varname, &key);
    if (found == NULL) {
        strncpy(key.value, value, VALUE_LEN);
        key.value[VALUE_LEN - 1] = 0;
        key.priority = priority;
        key.origin = NULL;
        return hash_set(&config_table, &key);
    }
    if (found->priority > priority)
        priority = found->priority;
    found->priority = priority;
    if (found->origin != NULL)
        free_filename_rec(found->origin);
    found->origin = NULL;
    strncpy(found->value, value, VALUE_LEN);
    found->value[VALUE_LEN - 1] = 0;
    return OK;
}

// Dromed.exe 0x005F0BA0: split "<var> <value> ; comment" in place.
static void config_parse_line(char *line, char **var, char **value, char **comment)
{
    char *p;

    *comment = NULL;
    *value = NULL;
    *var = NULL;
    for (p = line; *p != 0; ++p) {
        if (*p == ';') {
            *p = 0;
            *comment = p + 1;
            break;
        }
    }
    while (IsSpace(*line))
        ++line;
    if (*line == 0)
        return;
    for (p = line; !IsSpace(*p) && *p != 0; ++p)
        ;
    if (*p != 0) {
        *p = 0;
        do
            ++p;
        while (IsSpace(*p));
    }
    *var = line;
    *value = p;
}

// Dromed.exe 0x005F0C90
errtype config_init(void)
{
    if (config_init_count++ > 0)
        return ERR_NOEFFECT;
    return hash_init(&config_table, sizeof(config_elem), INITIAL_TBLSIZE, config_hashfunc,
                     config_equfunc);
}

// Dromed.exe 0x005F0CD0
errtype config_set_priority(const char *varname, uint priority)
{
    config_elem key, *found = Lookup(varname, &key);

    // The original writes through the lookup result without a test.
    if (found != NULL)
        found->priority = priority;
    return OK;
}

// Dromed.exe 0x005F0D30
errtype config_get_origin(const char *varname, char *buf, int buflen)
{
    config_elem key, *found = Lookup(varname, &key);

    if (found == NULL)
        return ERR_NOEFFECT;
    if (found->origin == NULL) {
        *buf = 0;
        return OK;
    }
    strncpy(buf, found->origin->name, (size_t)buflen);
    buf[buflen - 1] = 0;
    return OK;
}

// Dromed.exe 0x005F0DD0: a file only overrides lower or equal priorities.
static errtype config_set_from_file(const char *varname, const char *value, uint priority,
                                    filename_rec *origin)
{
    config_elem key, *found;

    if (varname == NULL)
        return ERR_NULL;
    found = Lookup(varname, &key);
    if (found == NULL) {
        strncpy(key.value, value, VALUE_LEN);
        key.value[VALUE_LEN - 1] = 0;
        key.priority = priority;
        key.origin = origin;
        ref_filename_rec(origin);
        return hash_set(&config_table, &key);
    }
    if (priority < found->priority)
        return ERR_NOEFFECT;
    found->priority = priority;
    if (found->origin != NULL)
        free_filename_rec(found->origin);
    found->origin = origin;
    ref_filename_rec(origin);
    strncpy(found->value, value, VALUE_LEN);
    found->value[VALUE_LEN - 1] = 0;
    return OK;
}

// Dromed.exe 0x005F0F00
errtype config_read_file(const char *file, uint (*readfunc)(char *var))
{
    char line[256];
    char *var, *value, *comment;
    filename_rec *origin;
    FILE *in;
    size_t length;
    uint priority;

    if (config_init_count < 1)
        return ERR_NULL;
    in = fopen(file, "r");
    if (in == NULL)
        return ERR_FOPEN;
    origin = alloc_filename_rec(file);
    while (fgets(line, sizeof(line), in) != NULL) {
        length = strlen(line);
        if (length > 0 && line[length - 1] == '\n')
            line[--length] = 0;
        if (length > 0 && line[length - 1] == '\r')
            line[--length] = 0;
        config_parse_line(line, &var, &value, &comment);
        priority = readfunc == NULL ? 1 : readfunc(var);
        if (priority != 0 && var != NULL)
            config_set_from_file(var, value, priority, origin);
    }
    fclose(in);
    free_filename_rec(origin);
    return OK;
}

// Dromed.exe 0x005F1020: "<var> <value>[;comment]" and a line end.
static void config_write_line(FILE *out, const char *var, const char *value, const char *comment)
{
    char line[256];
    size_t length;

    strcpy(line, var);
    strcat(line, " ");
    strcat(line, value);
    if (comment != NULL) {
        strcat(line, ";");
        strcat(line, comment);
    }
    strcat(line, "\r\n");
    length = strlen(line);
    if (fwrite(line, 1, length, out) != length)
        config_write_ok = FALSE;
}

// Dromed.exe 0x005F1130: append a writable variable that the old file
// did not have (transient and command line variables are never written).
static bool config_write_iter(void *elem, void *data)
{
    config_elem *e = (config_elem *)elem;
    write_iter_data *iter = (write_iter_data *)data;

    if (e->priority != PRIORITY_TRANSIENT && e->priority != 0xFFFFFFFFU &&
        (iter->write == NULL || iter->write(iter->filename, e->name)))
        config_write_line(iter->file, e->name, e->value, NULL);
    return FALSE;
}

// Dromed.exe 0x005F1180: "dir\name" into its directory and file name.
static void split_fname(char *path, char *dir, char *name)
{
    char *p, *base = path, saved;

    for (p = path; *p != 0; ++p)
        if (*p == '/' || *p == '\\' || *p == ':')
            base = p + 1;
    saved = *base;
    *base = 0;
    strcpy(dir, path);
    *base = saved;
    strcpy(name, base);
}

// Dromed.exe 0x005F1200
bool config_write_to_same_file(char *filename, char *var)
{
    char origin[260];

    config_get_origin(var, origin, sizeof(origin));
    return _stricmp(origin, filename) == 0;
}

// Dromed.exe 0x005F1240: copy file line by line into a temporary file
// (the name's first character replaced by '_': "_am.cfg"),
// replacing the values of known variables (whose lines are written
// whatever write says), append the other writable variables, then
// replace file. The table is restored from a copy afterwards. The
// original removes the written variables with config_unset, which also
// drops their file references although the restored table still holds
// them; here they are only taken out of the table.
errtype config_write_file(const char *file, writefunc write)
{
    Hashtable saved;
    char path[260], dir[80], name[64], temp[260];
    char line[256], copy[256];
    char *var, *value, *comment;
    config_elem key, *found;
    write_iter_data iter;
    FILE *out, *in;
    errtype result;

    result = hash_copy(&saved, &config_table);
    if (result != OK)
        return result;
    if (config_init_count < 1)
        return ERR_NULL;
    strncpy(path, file, sizeof(path) - 1);
    path[sizeof(path) - 1] = 0;
    split_fname(path, dir, name);
    strcpy(temp, dir);
    strcat(temp, "_");
    strcat(temp, name + 1);
    out = fopen(temp, "wb");
    if (out == NULL)
        return ERR_FOPEN;
    config_write_ok = TRUE;
    in = fopen(file, "rb");
    if (in != NULL) {
        while (!feof(in)) {
            fdgets(in, line, sizeof(line));
            if (feof(in) && line[0] == 0)
                break;
            strncpy(copy, line, sizeof(copy));
            config_parse_line(line, &var, &value, &comment);
            found = var != NULL ? Lookup(var, &key) : NULL;
            if (found == NULL || found->priority == PRIORITY_TRANSIENT ||
                found->priority == 0xFFFFFFFFU) {
                strcat(copy, "\r\n");
                fwrite(copy, 1, strlen(copy), out);
            } else {
                config_write_line(out, var, found->value, comment);
                hash_delete(&config_table, &key);
            }
        }
        fclose(in);
    }
    iter.file = out;
    iter.filename = (char *)file;
    iter.write = write;
    hash_iter(&config_table, config_write_iter, &iter);
    fclose(out);
    hash_destroy(&config_table);
    hash_copy(&config_table, &saved);
    hash_destroy(&saved);
    if (!config_write_ok) {
        DeleteFileA(temp);
    } else {
        DeleteFileA(file);
        MoveFileA(temp, file);
    }
    return config_write_ok ? OK : ERR_FOPEN;
}

// Dromed.exe 0x005F1550: cnt values, separated by spaces.
errtype config_set_value(const char *varname, int type, config_valptr fillvec, int cnt)
{
    char buf[256];
    char *p = buf;
    int i;

    buf[0] = 0;
    for (i = 0; i < cnt; ++i) {
        if (type == CONFIG_STRING_TYPE)
            strcpy(p, ((char **)fillvec)[i]);
        else if (type == CONFIG_INT_TYPE)
            sprintf(p, "%d", ((int *)fillvec)[i]);
        else if (type == CONFIG_FLOAT_TYPE)
            sprintf(p, "%.10g", (double)((float *)fillvec)[i]);  // _gcvt(value, 10)
        if (i < cnt - 1) {
            p += strlen(p);
            *p++ = ' ';
            *p = 0;
        }
    }
    return config_set_raw_value(varname, buf, config_default_priority);
}

// Dromed.exe 0x005F1640
errtype config_set_single_value(const char *varname, int type, config_valtype value)
{
    char buf[256];
    union {
        config_valtype slot;
        float f;
    } bits;

    buf[0] = 0;
    if (type == CONFIG_STRING_TYPE) {
        strcpy(buf, (const char *)value);
    } else if (type == CONFIG_INT_TYPE) {
        sprintf(buf, "%d", (int)(long)value);
    } else if (type == CONFIG_FLOAT_TYPE) {
        bits.slot = value;
        sprintf(buf, "%.10g", (double)bits.f);  // _gcvt(value, 10)
    }
    return config_set_raw_value(varname, buf, config_default_priority);
}

// Dromed.exe 0x005F16E0: up to *cnt (all when *cnt <= 0) tokens of the
// value into fillvec; *cnt becomes the number read.
bool config_get_value(const char *varname, int type, config_valptr fillvec, int *cnt)
{
    config_elem key, *found;
    int remaining = *cnt;
    char *start, *end, saved;

    if (remaining < 1)
        remaining = -1;
    *cnt = 0;
    found = Lookup(varname, &key);
    if (found == NULL)
        return FALSE;
    start = found->value;
    while (IsSpace(*start))
        ++start;
    // The original counts down from -1 for "all", which also stops at once.
    while (*start != 0 && remaining >= 1) {
        for (end = start; !IsSpace(*end) && *end != ',' && *end != 0; ++end)
            ;
        saved = *end;
        *end = 0;
        if (type == CONFIG_STRING_TYPE) {
            ((char **)fillvec)[*cnt] = (char *)malloc(strlen(start) + 1);
            strcpy(((char **)fillvec)[*cnt], start);
        } else if (type == CONFIG_INT_TYPE) {
            ((int *)fillvec)[*cnt] = atoi(start);
        } else if (type == CONFIG_FLOAT_TYPE) {
            ((float *)fillvec)[*cnt] = (float)atof(start);
        }
        *end = saved;
        --remaining;
        ++*cnt;
        if (*end != 0 && (IsSpace(*end) || *end == ','))
            ++end;
        while (*end != 0 && IsSpace(*end))
            ++end;
        start = end;
    }
    return TRUE;
}

// Dromed.exe 0x005F1920
bool config_get_single_value(const char *varname, int type, config_valptr value)
{
    int count = 1;

    return config_get_value(varname, type, value, &count) && count > 0;
}

// Dromed.exe 0x005F1960: also the "is defined" test (buf NULL, size 0).
bool config_get_raw(const char *varname, char *buf, int bufsize)
{
    config_elem key, *found = Lookup(varname, &key);

    if (found == NULL)
        return FALSE;
    if (bufsize > 0)
        strncpy(buf, found->value, (size_t)bufsize);
    return TRUE;
}

// Dromed.exe 0x005F19D0
static bool config_get_raw_all_iter(void *elem, void *data)
{
    config_elem *e = (config_elem *)elem;
    raw_all_data *iter = (raw_all_data *)data;

    strncpy(iter->buf, e->value, (size_t)iter->bufsize);
    return iter->func(e->name);
}

// Dromed.exe 0x005F1A00
void config_get_raw_all(ConfigIterFunc ifunc, char *buf, int bufsize)
{
    raw_all_data iter;

    iter.buf = buf;
    iter.bufsize = bufsize;
    iter.func = ifunc;
    hash_iter(&config_table, config_get_raw_all_iter, &iter);
}

// Dromed.exe 0x005F1A40: "name=value" / "name:value" (empty value
// unsets), "+name" defines, "-name" or "/name" unsets; with a switch
// handler, "-xyz" hands x, y, z to it, and a switch it accepts becomes the
// variable "<c>" with the rest of the argument (or the next one) as its
// value. Command line variables have priority 0xFFFFFFFF.
errtype config_parse_commandline(int argc, const char *argv[], bool (*do_switch)(char c))
{
    char arg[256], name[2];
    const char *value;
    char *assign, *end, saved, *sw;
    int i;

    for (i = 1; i < argc; ++i) {
        strncpy(arg, argv[i], sizeof(arg) - 1);
        arg[sizeof(arg) - 1] = 0;
        if (do_switch != NULL && (arg[0] == '/' || arg[0] == '-')) {
            for (sw = arg; sw[1] != 0; ++sw) {
                if (!do_switch(sw[1]))
                    continue;
                name[0] = sw[1];
                name[1] = 0;
                value = sw + 2;
                if (*value == 0) {
                    ++i;
                    value = i < argc ? argv[i] : config_empty_value;
                }
                config_set_raw_value(name, value, 0xFFFFFFFFU);
                break;
            }
        } else if (arg[0] == '+') {
            config_set_raw_value(arg + 1, config_empty_value, 0xFFFFFFFFU);
        } else if (arg[0] == '-' || arg[0] == '/') {
            config_unset(arg + 1);
        } else {
            assign = strpbrk(arg, config_assign_chars);
            if (assign == NULL)
                continue;
            for (end = arg; end < assign && !IsSpace(*end); ++end)
                ;
            saved = *end;
            *end = 0;
            if (assign[1] == 0)
                config_unset(arg);
            else
                config_set_raw_value(arg, assign + 1, 0xFFFFFFFFU);
            *end = saved;
        }
    }
    return OK;
}

// Dromed.exe 0x005F1BD0
errtype config_unset(const char *varname)
{
    config_elem key, *found = Lookup(varname, &key);

    if (found == NULL)
        return (errtype)-1;
    if (found->origin != NULL)
        free_filename_rec(found->origin);
    return hash_delete(&config_table, &key);
}

// Dromed.exe 0x005F1C40: the file references are not freed (the
// original's iteration does nothing).
errtype config_shutdown(void)
{
    if (--config_init_count > 0)
        return ERR_NOEFFECT;
    config_init_count = 0;
    return hash_destroy(&config_table);
}

// Dromed.exe 0x005F1C80
void config_set_writable_table(config_write_spec *table)
{
    config_writable_table = table;
}

// Dromed.exe 0x005F1C90: "@SWITCH:<var>" resets <var> to 0 and is not
// written; a table entry decides; a variable whose value is "@SWITCH:"
// is not written; everything else gets config_default_writability.
bool config_default_writable(char *filename, char *var)
{
    char buf[256];
    config_write_spec *spec;

    if (strncmp("@SWITCH:", var, 8) == 0) {
        config_set_single_value(var + 8, CONFIG_INT_TYPE, 0);
        return FALSE;
    }
    for (spec = config_writable_table; spec != NULL && spec->var != NULL; ++spec)
        if (strcmp(spec->var, var) == 0)
            return spec->writable;
    buf[0] = 0;
    config_get_raw(var, buf, sizeof(buf));
    if (strcmp(buf, "@SWITCH:") == 0)
        return FALSE;
    return config_default_writability;
}
