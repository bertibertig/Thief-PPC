/* Thief PPC: r:\prj\cam\src\command.c (Dromed.exe module command.obj), the
 * command system. Modules register arrays of commands (up to 256 arrays);
 * a command line is "<name> <params>": the name is found without regard
 * to case, and the command runs if one of its contexts is in
 * *command_context_ptr. Functions get their parameter converted to their
 * type; variables are set, or printed without a parameter; toggles flip.
 *
 * Left out: the "@@" prompt for a missing parameter (the editor's
 * prompt_* dialogs) and the command completion of the command line
 * (command_find, cur_command_help_str); "help" and "dump_cmds" only log. */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "command.h"
#include "thief_crt.h"
#include "thief_platform.h"

#define MAX_COMMAND_ARRAYS 0x100

ulong command_context = HK_ALL;
ulong *command_context_ptr = &command_context;

/* Dromed.exe 0x007B1BF0, 0x007B20F0, 0x007B24F0 */
static Command *s_arrays[MAX_COMMAND_ARRAYS];
static int s_counts[MAX_COMMAND_ARRAYS];
static int s_numArrays;

/* Dromed.exe 0x004090D0: an array once; its commands without contexts
 * get contexts. */
void CommandRegister(Command *commands, int count, ulong contexts)
{
    int i;

    if (s_numArrays == MAX_COMMAND_ARRAYS) {
        ThiefLog("CommandRegister: Too many independent definitions.");
        return;
    }
    if (count <= 0)
        return;
    for (i = 0; i < s_numArrays; ++i)
        if (s_arrays[i] == commands)
            return;
    s_arrays[s_numArrays] = commands;
    s_counts[s_numArrays] = count;
    for (i = 0; i < count; ++i)
        if (commands[i].contexts == 0)
            commands[i].contexts = contexts;
    ++s_numArrays;
}

/* Dromed.exe 0x00409150 */
Command *CommandFind(const char *name, int len)
{
    int i, j;

    for (i = 0; i < s_numArrays; ++i)
        for (j = 0; j < s_counts[i]; ++j)
            if ((int)strlen(s_arrays[i][j].name) == len && strncasecmp(s_arrays[i][j].name, name, len) == 0)
                return &s_arrays[i][j];
    return NULL;
}

/* Dromed.exe 0x004091F0 */
Command *CommandFindString(const char *name)
{
    return CommandFind(name, (int)strlen(name));
}

/* Dromed.exe 0x00409210: the first word is the command; params points
 * behind it. */
bool CommandParse(const char *input, Command **command, const char **params)
{
    const char *end;
    Command *found;

    while (*input != '\0' && isspace((uchar)*input))
        ++input;
    if (*input == '\0')
        return FALSE;
    for (end = input; *end != '\0' && !isspace((uchar)*end); ++end)
        ;
    found = CommandFind(input, (int)(end - input));
    if (found == NULL)
        return FALSE;
    *command = found;
    *params = end;
    return TRUE;
}

/* Dromed.exe 0x004092C0 */
char *CommandExecute(const char *cmd)
{
    Command *command;
    const char *params;

    if (cmd != NULL && cmd[0] != '\0' && cmd[0] != ';' && CommandParse(cmd, &command, &params)) {
        CommandExecuteParsed(command, params);
        return NULL;
    }
    return (char *)"No such Command";
}

/* Dromed.exe 0x00409310 */
bool CommandExecuteParam(const char *name, const char *params)
{
    Command *command = CommandFindString(name);

    if (command == NULL)
        return FALSE;
    CommandExecuteParsed(command, params);
    return TRUE;
}

/* Dromed.exe 0x00409340 */
static int atobool(const char *str)
{
    if (strcasecmp(str, "false") == 0)
        return 0;
    if (strcasecmp(str, "true") == 0)
        return 1;
    return atoi(str);
}

/* Dromed.exe 0x00409380. A function of a number without one gets 0 (1.37
 * calls it with whatever is on the stack). */
void CommandExecuteParsed(Command *command, const char *params)
{
    int have;

    if (!(*command_context_ptr & command->contexts))
        return;
    while (*params != '\0' && isspace((uchar)*params))
        ++params;
    if (strncmp("@@", params, 2) == 0)
        params += 2;
    have = params[0] != '\0';
    switch (command->type) {
    case FUNC_VOID:
        ((void (*)(void))command->val)();
        break;
    case FUNC_BOOL:
        ((void (*)(bool))command->val)(have ? (bool)atobool(params) : 0);
        break;
    case FUNC_INT:
        ((void (*)(int))command->val)(have ? atoi(params) : 0);
        break;
    case FUNC_FLOAT:
        ((void (*)(float))command->val)(have ? (float)atof(params) : 0.0f);
        break;
    case FUNC_DOUBLE:
        ((void (*)(double))command->val)(have ? atof(params) : 0.0);
        break;
    case FUNC_STRING:
        ((void (*)(const char *))command->val)(params);
        break;
    case VAR_BOOL:
        if (!have)
            ThiefLog("%s=%d", command->name, *(bool *)command->val);
        else
            *(bool *)command->val = (bool)atobool(params);
        break;
    case VAR_INT:
        if (!have)
            ThiefLog("%s=%d", command->name, *(int *)command->val);
        else
            *(int *)command->val = atoi(params);
        break;
    case VAR_STRING:
        strncpy((char *)command->val, params, CMD_STRING_LEN);
        break;
    case VAR_INT_ARRAY:
        ThiefLog("%s: integer arrays are not supported", command->name);
        break;
    case VAR_FLOAT:
        if (!have)
            ThiefLog("%s=%g", command->name, *(float *)command->val);
        else
            *(float *)command->val = (float)atof(params);
        break;
    case TOGGLE_BOOL:
        if (!have) {
            *(bool *)command->val = *(bool *)command->val == 0;
            ThiefLog("%s=%d", command->name, *(bool *)command->val);
        } else
            *(bool *)command->val = (bool)atobool(params);
        break;
    case TOGGLE_INT:
        if (have)
            *(int *)command->val = atoi(params);
        else
            *(int *)command->val = *(int *)command->val == 0;
        break;
    }
}

/* Dromed.exe 0x00409A20: the text up to the next comma into arg (at most
 * len - 1 chars); rest behind the comma and its spaces. FALSE at the end. */
int CommandParseStringArgs(const char *input, char *arg, int len, const char **rest)
{
    int i, n = 0;

    for (i = 0; input[i] != '\0' && input[i] != ','; ++i)
        if (n < len - 1)
            arg[n++] = input[i];
    arg[n] = '\0';
    if (input[i] == '\0') {
        *rest = NULL;
        return FALSE;
    }
    while (input[i + 1] == ' ')
        ++i;
    *rest = input + i + 1;
    return TRUE;
}

/* Dromed.exe 0x00409B40: each line of the file as a command. */
void CommandRunScript(const char *file)
{
    static char line[0x100];
    FILE *in = fopen(file, "r");
    size_t len;

    if (in == NULL)
        return;
    while (fgets(line, sizeof(line), in) != NULL) {
        line[sizeof(line) - 1] = '\0';
        len = strlen(line);
        if (len > 0 && line[len - 1] == '\n')
            line[len - 1] = '\0';
        CommandExecute(line);
    }
    fclose(in);
}

/* Dromed.exe 0x00409710 (help): the command and its kind. */
static void CommandHelp(const char *name)
{
    static const char *const kTypes[] = { "function", "bool function", "int function", "float function",
                                          "double function", "string function", "boolean variable",
                                          "integer variable", "string variable", "integer array",
                                          "float variable", "boolean toggle", "integer toggle" };
    Command *command = CommandFindString(name);

    if (command == NULL)
        ThiefLog("help: no command %s", name);
    else if (command->comment != NULL)
        ThiefLog("%s (%s)", command->comment, kTypes[command->type]);
    else
        ThiefLog("command: (%s)", kTypes[command->type]);
}

/* Dromed.exe 0x00409AA0 (dump_cmds): the names into the file. */
static void CommandDump(const char *file)
{
    FILE *out = fopen(file, "w");
    int i, j;

    if (out == NULL)
        return;
    for (i = 0; i < s_numArrays; ++i)
        for (j = 0; j < s_counts[i]; ++j)
            fprintf(out, "%s\n", s_arrays[i][j].name);
    fclose(out);
}

/* Dromed.exe 0x006A0068 */
static Command s_commands[] = {
    { "help", FUNC_STRING, (void *)CommandHelp, "shows command info", 0 },
    { "run", FUNC_STRING, (void *)CommandRunScript, "run commands in file", 0 },
    { "dump_cmds", FUNC_STRING, (void *)CommandDump, "dump command list to file", 0 },
};

/* Dromed.exe 0x00409BC0 */
void CommandInit(void)
{
    CommandRegister(s_commands, 3, HK_ALL);
}
