// Thief PPC: x:\prj\tech\libsrc\config\config.h. Config variables from
// *.cfg files ("<name> <value> ; comment") and the command line
// ("name=value", "+name", "-name", switches): case-insensitive names of up
// to 50 characters, raw values of up to 79 characters that are read as
// lists of strings, ints or floats separated by spaces or commas. Each
// variable has a priority; a file only overrides variables of lower or
// equal priority, priority 0 marks it as never written back.
#ifndef CONFIG_H
#define CONFIG_H

#include "lg.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VARNAME_LEN 50
#define CONFIG_DFT_LO_PRI 3
#define CONFIG_DFT_HI_PRI 6

#define CONFIG_STRING_TYPE 0
#define CONFIG_INT_TYPE 1
#define CONFIG_FLOAT_TYPE 2

#define PRIORITY_TRANSIENT 0

// A value is a char *, an int or a float, passed in a pointer-sized slot.
typedef void *config_valtype;
typedef void *config_valptr;

typedef bool (*writefunc)(char *filename, char *var);
typedef bool (*ConfigIterFunc)(char *var);

errtype config_init(void);
errtype config_shutdown(void);

// readfunc maps a variable name to the priority it is read with; 0 skips
// it. NULL reads every variable with priority 1.
errtype config_read_file(const char *file, uint (*readfunc)(char *var));
// Rewrites file: its lines stay, the values of variables that write()
// accepts are replaced, the remaining writable variables are appended.
errtype config_write_file(const char *file, writefunc write);
bool config_write_to_same_file(char *filename, char *var);

// String values (CONFIG_STRING_TYPE) are malloc'ed copies.
bool config_get_value(const char *varname, int type, config_valptr fillvec, int *cnt);
errtype config_set_value(const char *varname, int type, config_valptr fillvec, int cnt);
errtype config_set_single_value(const char *varname, int type, config_valtype value);
bool config_get_single_value(const char *varname, int type, config_valptr value);
bool config_get_raw(const char *varname, char *buf, int bufsize);
void config_get_raw_all(ConfigIterFunc ifunc, char *buf, int bufsize);

#define config_set_int(varname, val) \
    config_set_single_value(varname, CONFIG_INT_TYPE, (config_valtype)(long)(val))
#define config_set_string(varname, val) \
    config_set_single_value(varname, CONFIG_STRING_TYPE, (config_valtype)(val))
#define config_get_int(varname, valptr) \
    config_get_single_value(varname, CONFIG_INT_TYPE, (config_valptr)(valptr))
#define config_get_word(varname, valptr) \
    config_get_single_value(varname, CONFIG_STRING_TYPE, (config_valptr)(valptr))
#define config_get_float(varname, valptr) \
    config_get_single_value(varname, CONFIG_FLOAT_TYPE, (config_valptr)(valptr))
#define config_is_defined(var) config_get_raw(var, NULL, 0)

errtype config_unset(const char *varname);
errtype config_set_priority(const char *varname, uint priority);
errtype config_get_origin(const char *varname, char *buf, int buflen);

extern uint config_default_priority;

errtype config_parse_commandline(int argc, const char *argv[], bool (*do_switch)(char c));
int config_compare(const char *var1, const char *var2);

typedef struct _config_write_spec {
    char *var;
    bool writable;
} config_write_spec;

void config_set_writable_table(config_write_spec *table);
bool config_default_writable(char *filename, char *var);
extern bool config_default_writability;

#ifdef __cplusplus
}
#endif

#endif
