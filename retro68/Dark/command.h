/* Thief PPC: r:\prj\cam\src\command.h, the command system: named
 * commands (functions and variables) that the key bindings, the command
 * line and scripts run ("inv_select sword", "game_mode 640,480"). */
#ifndef COMMAND_H
#define COMMAND_H

#include "lg.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The contexts a command runs in (contexts.h). */
#define HK_ALL 0xFFFFFFFF

typedef enum {
    FUNC_VOID,
    FUNC_BOOL,
    FUNC_INT,
    FUNC_FLOAT,
    FUNC_DOUBLE,
    FUNC_STRING,
    VAR_BOOL,
    VAR_INT,
    VAR_STRING,
    VAR_INT_ARRAY,
    VAR_FLOAT,
    TOGGLE_BOOL,
    TOGGLE_INT
} CommandType;

#define CMD_STRING_LEN 32

/* 20 bytes, as 1.37's. val is the function or the variable. */
typedef struct {
    const char *name;
    CommandType type;
    void *val;
    const char *comment;
    ulong contexts;
} Command;

/* The context mask commands are checked against. */
extern ulong command_context;
extern ulong *command_context_ptr;

void CommandInit(void);
/* NULL if the command exists (it ran when its context allows), else an
 * error text. */
char *CommandExecute(const char *cmd);
/* Commands without contexts get these. */
void CommandRegister(Command *commands, int count, ulong contexts);
Command *CommandFind(const char *name, int len);
Command *CommandFindString(const char *name);
bool CommandParse(const char *input, Command **command, const char **params);
void CommandExecuteParsed(Command *command, const char *params);
bool CommandExecuteParam(const char *name, const char *params);
int CommandParseStringArgs(const char *input, char *arg, int len, const char **rest);
void CommandRunScript(const char *file);

#define COMMANDS(x, y) CommandRegister(x, sizeof(x) / sizeof(x[0]), y)

#ifdef __cplusplus
}
#endif

#endif
