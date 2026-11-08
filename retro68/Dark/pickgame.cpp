// Thief PPC: r:\prj\cam\src\pickgame.cpp.

#include <stdio.h>
#include <string.h>

#include "config.h"
#include "drkinit.h"
#include "pickgame.h"
#include "win32.h"

#define MAX_GAME_VARS 256

struct sGameDesc {
    const char *name;
    void (*create)(void);
};

// Dromed.exe 0x00696838: DromEd also lists "shock" (CreateShock); the
// last entry (no name) is the default.
static const sGameDesc GameTable[] = {
    { "dark", CreateDark },
    { NULL, CreateDark },
};

static const char *s_pPrefix;
static char **s_ppVars;
static unsigned s_nVars;

// Dromed.exe 0x00436920: collect the names of the "<game>_" variables
// (a cDynArray<char *> of new char[80] in the original).
static bool collect_game_var(char *var)
{
    char *copy;

    if (_strnicmp(var, s_pPrefix, strlen(s_pPrefix)) != 0 || s_nVars >= MAX_GAME_VARS)
        return FALSE;
    copy = new char[80];
    strcpy(copy, var);
    s_ppVars[s_nVars++] = copy;
    return FALSE;
}

// Dromed.exe 0x004367C0: "<game>_<var> <value>" becomes the transient
// "<var> <value>"; <game> is defined (empty, transient).
static void strip_game_prefix(const char *game)
{
    char prefix[32], value[80];
    const char *var;
    unsigned i;

    if (game == NULL)
        return;
    sprintf(prefix, "%s_", game);
    s_pPrefix = prefix;
    s_ppVars = new char *[MAX_GAME_VARS];
    s_nVars = 0;
    config_get_raw_all(collect_game_var, value, sizeof(value));
    for (i = 0; i < s_nVars; ++i) {
        var = s_ppVars[i] + strlen(prefix);
        config_get_raw(s_ppVars[i], value, sizeof(value));
        config_set_single_value(var, CONFIG_STRING_TYPE, (config_valtype)value);
        config_set_priority(var, PRIORITY_TRANSIENT);
        delete[] s_ppVars[i];
    }
    config_set_single_value(game, CONFIG_STRING_TYPE, (config_valtype) "");
    config_set_priority(game, PRIORITY_TRANSIENT);
    delete[] s_ppVars;
    s_ppVars = NULL;
}

// Dromed.exe 0x00436770
void AppSelectGame(const char *game)
{
    const sGameDesc *desc;

    strip_game_prefix(game);
    for (desc = GameTable; desc->name != NULL; ++desc)
        if (game != NULL && _stricmp(game, desc->name) == 0)
            break;
    if (desc->create != NULL)
        desc->create();
}
