// Thief PPC: r:\prj\cam\src\cfgtool.c, the config helpers of the game.
#ifndef CFGTOOL_H
#define CFGTOOL_H

#include "lg.h"

#ifdef __cplusplus
extern "C" {
#endif

// config_load every file named by a variable whose name starts with
// prefix ("include_user_cfg user.cfg"), found through include_path.
void process_config_includes(const char *prefix);
// fname looked up in the directories of the config variable pathvar.
bool find_file_in_config_path(char *buf, const char *fname, const char *pathvar);
// Runs the script (script_path) of every config variable starting with
// prefix.
void process_config_scripts(const char *prefix);

#ifdef __cplusplus
}
#endif

#endif
