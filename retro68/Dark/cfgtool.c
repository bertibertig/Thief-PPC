// Thief PPC: r:\prj\cam\src\cfgtool.c. The config commands (set_config,
// get_config, eval, ifdef, ifndef, undef) follow with their first user.

#include <string.h>

#include "cfg.h"
#include "cfgtool.h"
#include "command.h"
#include "datapath.h"
#include "win32.h"

#define MAX_INCLUDES 64
#define INCLUDE_LEN 80

static int s_nIncludes;
static char *s_pValue;
static const char *s_pPrefix;
static char *s_pIncludes;

// Dromed.exe 0x00408F40: remember the value of each prefixed variable.
static bool collect_include(char *var)
{
    if (_strnicmp(s_pPrefix, var, strlen(s_pPrefix)) == 0 && s_nIncludes < MAX_INCLUDES) {
        strncpy(s_pIncludes + s_nIncludes * INCLUDE_LEN, s_pValue, INCLUDE_LEN);
        ++s_nIncludes;
    }
    return FALSE;
}

// Dromed.exe 0x00408E90
void process_config_includes(const char *prefix)
{
    char value[INCLUDE_LEN], path[256];
    int i;

    s_pValue = value;
    s_pPrefix = prefix;
    s_nIncludes = 0;
    s_pIncludes = (char *)f_malloc(MAX_INCLUDES * INCLUDE_LEN);
    config_get_raw_all(collect_include, value, INCLUDE_LEN);
    for (i = 0; i < s_nIncludes; ++i) {
        find_file_in_config_path(path, s_pIncludes + i * INCLUDE_LEN, "include_path");
        config_load(path);
    }
    f_free(s_pIncludes);
    s_pIncludes = NULL;
}

static char *s_pScriptValue;      // 0x007B1BD8
static const char *s_pScriptPrefix; // 0x007B1BDC

// Dromed.exe 0x00408FD0: runs the script file each prefixed variable
// names (found through script_path).
static bool run_config_script(char *var)
{
    char path[INCLUDE_LEN];

    if (_strnicmp(s_pScriptPrefix, var, strlen(s_pScriptPrefix)) == 0) {
        find_file_in_config_path(path, s_pScriptValue, "script_path");
        CommandRunScript(path);
    }
    return FALSE;
}

// Dromed.exe 0x00408FA0: game mode's first frame runs game_script and
// game_always_script this way.
void process_config_scripts(const char *prefix)
{
    char value[INCLUDE_LEN];

    s_pScriptValue = value;
    s_pScriptPrefix = prefix;
    config_get_raw_all(run_config_script, value, INCLUDE_LEN);
}

// Dromed.exe 0x00409030
bool find_file_in_config_path(char *buf, const char *fname, const char *pathvar)
{
    char paths[INCLUDE_LEN];
    Datapath datapath;
    bool found;

    memset(paths, 0, sizeof(paths));
    memset(&datapath, 0, sizeof(datapath));
    config_get_raw(pathvar, paths, INCLUDE_LEN);
    DatapathAdd(&datapath, paths);
    found = DatapathFind(&datapath, fname, buf, INCLUDE_LEN);
    DatapathFree(&datapath);
    return found;
}
