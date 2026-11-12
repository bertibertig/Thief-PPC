// Thief PPC: x:\prj\tech\libsrc\inputbnd\ibvarman.cpp (Dromed.exe module
// ibvarman.obj), the input binder's variables and command language.
//
// A command line is tokenized (spaces; "quoted" tokens; '=' a token of its
// own; ';' starts a comment except as the key of bind/unbind or after
// "control:"; "$var" becomes the variable's value, alias variables their
// command), then is one of bind, unbind, ibset, alias, ibunset, echo,
// loadbnd, savebnd, or a variable command: "name [value | abs value |
// delta d | toggle v]", with "+name"/"-name" making the channel of the
// control ("control: <name>", "cmd_line" when typed) active or inactive.
// The variable's value is its channels' aggregate (its own value when no
// channel is active); its proc runs when that changes. Anything that is
// not a variable goes to the master process callback.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "lg.h"
#include "ibmapper.h"
#include "ibvarman.h"
#include "thief_crt.h"

// The binder's error texts (0x007A8988...).
static char kSyntaxError[] = "Syntax error";
static char kChannelNotFound[] = "Channel not found";
static char kVariableNotFound[] = "Variable not found";
static char kVariableReserved[] = "Variable is reserved";
static char kFieldTooLong[] = "Field too long";
static char kFileNotFound[] = "File not found";

#define TOKEN_MAX 32
#define TOKEN_LEN 0x80

cIBVariableManager *g_IB_variable_manager;

// Dromed.exe 0x00636B00: the largest active channel (the first of equal
// ones).
extern "C" int IBMaxActiveAgg(intrnl_var_channel **channels, long count, char *buf)
{
    intrnl_var_channel *best = NULL;
    double bestVal = 0, val;
    int found = FALSE;

    for (; count > 0; --count, ++channels) {
        if (!(*channels)->active)
            continue;
        val = atof((*channels)->val);
        if (bestVal < val || !found) {
            best = *channels;
            found = TRUE;
            bestVal = val;
        }
    }
    if (found)
        strcpy(buf, best->val);
    return found;
}

// Dromed.exe 0x00636B80: the sum of the active channels.
extern "C" int IBAddActiveAgg(intrnl_var_channel **channels, long count, char *buf)
{
    double sum = 0;
    int found = FALSE;

    for (; count > 0; --count, ++channels)
        if ((*channels)->active) {
            found = TRUE;
            sum = atof((*channels)->val) + sum;
        }
    if (found)
        sprintf(buf, "%8.8f", sum);
    return found;
}

// Dromed.exe 0x00636BF0
cIBVariableManager::cIBVariableManager() : m_bnd_path(NULL)
{
    Init();
}

// Dromed.exe 0x00636C40
void cIBVariableManager::Init()
{
    m_glob_cb = NULL;
    SetBndSearchPath((char *)".");
    g_IB_variable_manager = this;
    m_glob_agg = IBMaxActiveAgg;
}

// Dromed.exe 0x00636C70
cIBVariableManager::~cIBVariableManager()
{
    VarUnsetAll();
    delete[] m_bnd_path;
}

static void Lower(char *str)
{
    _strlwr(str);
}

// Dromed.exe 0x00636D70: new variables are added with a "cmd_line"
// channel; known ones take the value and the procs. FALSE if a name or
// value is too long (the ones before it are set).
int cIBVariableManager::VarSet(IB_var *vars, int alias)
{
    char name[IB_VARSTRMAX];
    char *channel[2];
    intrnl_var *var;

    for (; vars->name[0] != '\0'; ++vars) {
        if (strlen(vars->name) >= IB_VARSTRMAX || strlen(vars->val) >= IB_VARSTRMAX)
            return FALSE;
        strcpy(name, vars->name);
        Lower(name);
        var = m_vars.Find(name);
        if (var != NULL) {
            strcpy(var->val, vars->val);
            Lower(var->val);
            var->cb = vars->cb;
            var->agg = vars->agg;
            continue;
        }
        var = new intrnl_var;
        memcpy((IB_var *)var, vars, sizeof(IB_var));
        var->stamp = 0;
        if (alias)
            var->flags |= IBFLAG_ALIAS;
        if (var->val[0] == '\0')
            sprintf(var->val, "%8.8f", 0.0);
        strcpy(var->last_val, var->val);
        Lower(var->name);
        Lower(var->val);
        m_vars.Add(var->name, var);
        channel[0] = (char *)"cmd_line";
        channel[1] = var->name;
        AddChannel(channel);
    }
    return TRUE;
}

// Dromed.exe 0x00637210
int cIBVariableManager::VarSet(IB_var *vars, long count, int alias)
{
    IB_var *list = new IB_var[count + 1];
    int result;

    memcpy(list, vars, count * sizeof(IB_var));
    list[count].name[0] = '\0';
    result = VarSet(list, alias);
    delete[] list;
    return result;
}

// Dromed.exe 0x00637290: names until an empty one; user: only the user's
// own variables (ibset, alias) may go.
char *cIBVariableManager::VarUnset(char **names, int user)
{
    intrnl_var *var;

    for (; **names != '\0'; ++names) {
        var = m_vars.Find(*names);
        if (var == NULL)
            return kVariableNotFound;
        if (user && !(var->flags & IBFLAG_USER))
            return kVariableReserved;
        m_vars.Delete(*names, TRUE, var);
    }
    return NULL;
}

// Dromed.exe 0x006376A0
char *cIBVariableManager::VarUnset(char **names, long count, int user)
{
    char **list = new char *[count + 1];
    char *result;
    static char empty[1];

    memcpy(list, names, count * sizeof(char *));
    list[count] = empty;
    result = VarUnset(list, user);
    delete[] list;
    return result;
}

// Dromed.exe 0x00637770
char *cIBVariableManager::VarUnsetAll()
{
    m_vars.DeleteAll(TRUE);
    return NULL;
}

// "<prefix><control>[ <cmd>]" as a new string.
static char *Concat(const char *prefix, const char *control, const char *cmd)
{
    char *str = new char[strlen(prefix) + strlen(control) + (cmd ? strlen(cmd) + 1 : 0) + 1];

    strcpy(str, prefix);
    strcat(str, control);
    if (cmd != NULL) {
        strcat(str, " ");
        strcat(str, cmd);
    }
    return str;
}

static int IsModifier(const char *control)
{
    return strcmp(control, "shift") == 0 || strcmp(control, "alt") == 0 || strcmp(control, "ctrl") == 0;
}

// Dromed.exe 0x006378C0: one command line (lowered in place). bind first
// unbinds the control; "shift", "alt" and "ctrl" also bind and unbind
// their left and right keys.
char *cIBVariableManager::Cmd(char *cmd, int alreadyDown)
{
    char *result = NULL, *str;
    char **tokens, **loc;
    long count, locCount;
    intrnl_var *var;

    _strlwr(cmd);
    tokens = Tokenize(cmd, &count, TRUE);
    if (count == 0 || tokens[0][0] == ';') {
        FreeTokens(tokens, count);
        return NULL;
    }
    if (strcmp(tokens[0], "bind") == 0) {
        if (count < 2)
            result = kSyntaxError;
        else if (strlen(tokens[1]) >= IB_VARSTRMAX || (count == 3 && strlen(tokens[2]) >= IB_VALSTRMAX))
            result = kFieldTooLong;
        else if (count == 2)
            result = g_IB_input_mapper->PeekBind(tokens[1], TRUE);
        else {
            // The control and the command as written (aliases kept).
            loc = Tokenize(cmd, &locCount, FALSE);
            if (locCount == 2 || locCount == 3) {
                char *bind[2];

                bind[0] = loc[1];
                bind[1] = locCount == 3 ? loc[2] : (char *)"";
                if (IsModifier(loc[1])) {
                    str = Concat("bind l", loc[1], locCount == 3 ? loc[2] : NULL);
                    Cmd(str, FALSE);
                    str[5] = 'r';
                } else
                    str = Concat("unbind ", loc[1], NULL);
                Cmd(str, FALSE);
                delete[] str;
                result = g_IB_input_mapper->Bind(bind);
                // Bind replaced the control by its normal form.
                loc[1] = bind[0];
                if (result == NULL)
                    AddChannel(tokens + 1);
            } else
                result = kSyntaxError;
            FreeTokens(loc, locCount);
        }
    } else if (strcmp(tokens[0], "unbind") == 0) {
        if (count != 2)
            result = kSyntaxError;
        else if (strlen(tokens[1]) >= IB_VARSTRMAX)
            result = kFieldTooLong;
        else {
            char *name;

            if (IsModifier(tokens[1])) {
                str = Concat("unbind l", tokens[1], NULL);
                Cmd(str, FALSE);
                str[7] = 'r';
                Cmd(str, FALSE);
                delete[] str;
            }
            name = new char[IB_VARSTRMAX];
            name[0] = '\0';
            result = g_IB_input_mapper->Unbind(tokens[1], &name);
            if (result == NULL && name[0] != '\0')
                SubtractChannel(name, tokens[1]);
            delete[] name;
        }
    } else if (strcmp(tokens[0], "ibset") == 0 || strcmp(tokens[0], "alias") == 0) {
        if (count != 2 && count != 3)
            result = kSyntaxError;
        else if (strlen(tokens[1]) >= IB_VARSTRMAX || (count == 3 && strlen(tokens[2]) >= IB_VARSTRMAX))
            result = kFieldTooLong;
        else {
            char name[IB_VARSTRMAX];

            strcpy(name, tokens[1]);
            _strlwr(name);
            var = m_vars.Find(name);
            if (var == NULL) {
                IB_var add[2];

                memset(add, 0, sizeof(add));
                strcpy(add[0].name, name);
                strcpy(add[0].val, count == 3 ? tokens[2] : "0");
                add[0].flags = IBFLAG_USER;
                VarSet(add, strcmp(tokens[0], "alias") == 0);
            } else if (count == 3) {
                strcpy(var->val, tokens[2]);
                _strlwr(var->val);
            }
        }
    } else if (strcmp(tokens[0], "ibunset") == 0) {
        // 1.37 tests "alias" here again (never reached).
        if (count != 2)
            result = kSyntaxError;
        else if (strlen(tokens[1]) >= IB_VARSTRMAX)
            result = kFieldTooLong;
        else
            result = VarUnset(tokens + 1, 1, TRUE);
    } else if (strcmp(tokens[0], "echo") == 0) {
        TokensToStr(m_misc_str, sizeof(m_misc_str), tokens + 1, count - 1);
        result = m_misc_str;
    } else if (strcmp(tokens[0], "loadbnd") == 0)
        result = count == 2 ? LoadBnd(tokens[1], NULL) : kSyntaxError;
    else if (strcmp(tokens[0], "savebnd") == 0) {
        if (count == 2)
            g_IB_input_mapper->SaveBnd(tokens[1], NULL);
        else
            result = kSyntaxError;
    } else if (count > 0 && tokens[0][0] != '\0')
        result = ProcessCommand(tokens, count, alreadyDown);
    FreeTokens(tokens, count);
    return result;
}

// Dromed.exe 0x006382E0 (LoadBnd does not use it in 1.37)
void cIBVariableManager::SetBndSearchPath(char *path)
{
    delete[] m_bnd_path;
    m_bnd_path = new char[strlen(path) + 1];
    strcpy(m_bnd_path, path);
}

// Dromed.exe 0x00638340: a variable command; the value it leaves goes to
// the proc when it differs from the last one.
char *cIBVariableManager::ProcessCommand(char **tokens, long count, int alreadyDown)
{
    // 0x00AA62B8 and 0x00AA6238: the whole command for the callback.
    static char glued[256], stripped[256];
    char control[IB_VARSTRMAX], final[IB_VARSTRMAX];
    char c = tokens[0][0], *val, *result = NULL;
    int toggle = c == '+' || c == '-', have = FALSE, idx;
    tBindAggCallback agg;
    tBindProcCallback cb;
    intrnl_var_channel *channel;
    intrnl_var *var;

    strcpy(control, "cmd_line");
    var = m_vars.Find(tokens[0] + toggle);
    if (var == NULL) {
        if (m_glob_cb == NULL)
            return NULL;
        GlueTokens(glued, tokens, count);
        g_IB_input_mapper->StripControl(stripped, glued);
        return m_glob_cb(stripped, NULL, alreadyDown);
    }
    if (count > 2 && strcmp(tokens[count - 2], "control:") == 0) {
        strncpy(control, tokens[count - 1], IB_VARSTRMAX - 1);
        control[IB_VARSTRMAX - 1] = '\0';
        count -= 2;
    }
    if (!toggle)
        val = var->val;
    else {
        channel = var->channels.Find(control);
        if (channel == NULL)
            return kChannelNotFound;
        channel->active = c == '+';
        channel->stamp = ++var->stamp;
        val = channel->val;
    }
    if (count < 2) {
        if (toggle)
            strcpy(val, c == '+' ? "1.0" : "0.0");
        else
            sprintf(val, "%8.8f", 1.0 - floor(atof(val) + 0.5));
    } else if (strcmp(tokens[1], "delta") == 0) {
        if (count > 2)
            sprintf(val, "%8.8f", atof(tokens[2]) + atof(val));
    } else if (strcmp(tokens[1], "toggle") == 0) {
        if (count == 3)
            strcpy(val, atof(val) == 0.0 ? tokens[2] : "0");
        else
            sprintf(val, "%8.8f", 1.0 - floor(atof(val) + 0.5));
    } else {
        idx = strcmp(tokens[1], "abs") == 0 ? 2 : 1;
        if (idx < count) {
            strncpy(val, tokens[idx], IB_VARSTRMAX - 1);
            val[IB_VARSTRMAX - 1] = '\0';
        }
    }
    agg = var->agg != NULL ? var->agg : m_glob_agg;
    if (agg != NULL) {
        int n = var->channels.GetNumNodes(), i;
        intrnl_var_channel **list = new intrnl_var_channel *[n ? n : 1];

        for (i = 0; i < n; ++i)
            list[i] = var->channels.GetItem(i);
        have = agg(list, n, final);
        delete[] list;
    }
    if (!have) {
        strncpy(final, var->val, IB_VARSTRMAX - 1);
        final[IB_VARSTRMAX - 1] = '\0';
    }
    if (strcmp(final, var->last_val) == 0)
        return NULL;
    cb = var->cb != NULL ? var->cb : m_glob_cb;
    if (cb != NULL)
        result = cb(var->name, final, alreadyDown);
    strcpy(var->last_val, final);
    return result;
}

// Dromed.exe 0x006389B0
char *cIBVariableManager::GetVarVal(char *val, char *name)
{
    intrnl_var *var = m_vars.Find(name);

    if (var == NULL) {
        *val = '\0';
        return kVariableNotFound;
    }
    strcpy(val, var->val);
    return NULL;
}

// Dromed.exe 0x00638AA0: tokens[0] the control, tokens[1] the command
// bound to it. Its channel holds the command's value ("toggle"/"delta"
// first make it one); a bare "+name" channel toggles (0 to start).
char *cIBVariableManager::AddChannel(char **tokens)
{
    char c = tokens[1][0];
    long count;
    char **cmd = Tokenize(tokens[1] + (c == '+' || c == '-'), &count, FALSE);
    intrnl_var_channel *channel;
    intrnl_var *var;
    int idx = 1;

    if (count == 0) {
        FreeTokens(cmd, 0);
        return kSyntaxError;
    }
    var = m_vars.Find(cmd[0]);
    if (var == NULL) {
        FreeTokens(cmd, count);
        return kVariableNotFound;
    }
    channel = new intrnl_var_channel;
    memset(channel, 0, sizeof(*channel));
    if (count < 2) {
        channel->adj_type = 2;
        sprintf(channel->val, "%8.8f", 0.0);
    } else {
        channel->adj_type = 0;
        if (strcmp(cmd[1], "delta") == 0) {
            channel->adj_type = 1;
            idx = 2;
        } else if (strcmp(cmd[1], "toggle") == 0) {
            channel->adj_type = 2;
            idx = 2;
        }
        if (count <= idx)
            sprintf(channel->val, "%8.8f", 0.0);
        else {
            strncpy(channel->val, cmd[idx], IB_VARSTRMAX - 1);
            channel->val[IB_VARSTRMAX - 1] = '\0';
        }
    }
    channel->context = g_IB_input_mapper->m_context;
    var->channels.Add(tokens[0], channel);
    FreeTokens(cmd, count);
    return NULL;
}

// Dromed.exe 0x00638EC0: the channel of the control in the current
// context.
char *cIBVariableManager::SubtractChannel(char *name, char *control)
{
    intrnl_var *var = m_vars.Find(name);
    intrnl_var_channel *channel;

    if (var == NULL)
        return kVariableNotFound;
    channel = FindContextChannel(var, control);
    if (channel == NULL)
        return kChannelNotFound;
    var->channels.Delete(control, TRUE, channel);
    return NULL;
}

// Dromed.exe 0x00639240
intrnl_var_channel *cIBVariableManager::FindContextChannel(intrnl_var *var, char *control)
{
    int i = var->channels.FindIndex(control);

    if (i < 0)
        return NULL;
    for (; i < var->channels.GetNumNodes() && strcmp(var->channels.GetKey(i), control) == 0; ++i)
        if (var->channels.GetItem(i)->context == g_IB_input_mapper->m_context)
            return var->channels.GetItem(i);
    return NULL;
}

// Dromed.exe 0x00639490: each line a command; with a prefix only the
// lines starting with it, without it. As in 1.37 a last line ending in a
// newline runs twice (fgets fails at the end and leaves it in the buffer).
char *cIBVariableManager::LoadBnd(char *file, char *prefix)
{
    char line[128];
    char **tokens;
    long count;
    FILE *fp = fopen(file, "r");

    if (fp == NULL)
        return kFileNotFound;
    line[0] = '\0';
    do {
        fgets(line, 0x7F, fp);
        if (prefix == NULL)
            Cmd(line, FALSE);
        else {
            tokens = g_IB_variable_manager->Tokenize(line, &count, TRUE);
            if (count != 0 && strcmp(tokens[0], prefix) == 0)
                Cmd(line + strlen(tokens[0]), FALSE);
            g_IB_variable_manager->FreeTokens(tokens, count);
        }
    } while (!feof(fp));
    fclose(fp);
    return NULL;
}

// 0x006399B0
static void SkipWhiteSpace(char **str)
{
    while (**str == ' ')
        ++*str;
}

// 0x006399E0: up to sep, '=' or the line's end; sep itself is skipped.
static void GetChunk(char *buf, char **str, char sep)
{
    char *end = buf + TOKEN_LEN - 1;
    char c;

    for (c = **str; c != sep && c != '=' && c != '\0' && c != '\r' && c != '\n'; c = *++*str)
        if (buf < end)
            *buf++ = c;
    *buf = '\0';
    if (c != '=' && c != '\0' && c != '\r' && c != '\n')
        ++*str;
}

// Dromed.exe 0x006395B0
char **cIBVariableManager::Tokenize(char *str, long *count, int expandAlias)
{
    char *tmp[TOKEN_MAX], name[TOKEN_LEN];
    char **tokens, **sub;
    long n = 0, subCount, i;
    int iter = 0, dollar;
    char c, sep;
    intrnl_var *var;

    if (str == NULL)
        return NULL;
    if (*str == '\0' || *str == '\r' || *str == '\n') {
        tokens = new char *[1];
        tokens[0] = new char[1];
        tokens[0][0] = '\0';
        *count = 1;
        return tokens;
    }
    for (i = 0; i < TOKEN_MAX; ++i)
        tmp[i] = new char[TOKEN_LEN];
    SkipWhiteSpace(&str);
    do {
        c = *str;
        if (c == '\0' || c == '\r' || c == '\n')
            break;
        if (c == '"') {
            ++str;
            sep = '"';
        } else if (c == ';') {
            if (n < 1)
                break;
            if (n == 1) {
                if (strcmp(tmp[0], "bind") != 0 && strcmp(tmp[0], "unbind") != 0)
                    break;
            } else if (strcmp(tmp[n - 1], "control:") != 0)
                break;
            sep = ' ';
        } else
            sep = ' ';
        if (*str == '=') {
            strcpy(tmp[n], "=");
            ++iter;
            ++str;
        } else {
            dollar = *str == '$';
            GetChunk(tmp[n], &str, sep);
            var = m_vars.Find(tmp[n]);
            if (dollar || (expandAlias && var != NULL && (var->flags & IBFLAG_ALIAS))) {
                strcpy(name, tmp[n] + dollar);
                GetVarVal(tmp[n], name);
                sub = Tokenize(tmp[n], &subCount, TRUE);
                for (i = 0; i < subCount; ++i)
                    if (n + i < TOKEN_MAX) {
                        strncpy(tmp[n + i], sub[i], TOKEN_LEN - 1);
                        tmp[n + i][TOKEN_LEN - 1] = '\0';
                    }
                FreeTokens(sub, subCount);
                n += subCount - 1;
                // The port stops at 32 tokens (1.37 writes past them).
                if (n >= TOKEN_MAX - 1) {
                    n = TOKEN_MAX - 1;
                    iter = TOKEN_MAX;
                }
            }
        }
        ++n;
        SkipWhiteSpace(&str);
        ++iter;
    } while (iter < TOKEN_MAX);
    *count = n;
    tokens = new char *[n ? n : 1];
    for (i = 0; i < n; ++i) {
        tokens[i] = new char[strlen(tmp[i]) + 1];
        strcpy(tokens[i], tmp[i]);
    }
    for (i = 0; i < TOKEN_MAX; ++i)
        delete[] tmp[i];
    return tokens;
}

// Dromed.exe 0x00639A40: the tokens with spaces between them.
void cIBVariableManager::GlueTokens(char *str, char **tokens, long count)
{
    TokensToStr(str, 256, tokens, count);
}

// Dromed.exe 0x00639AC0
void cIBVariableManager::FreeTokens(char **tokens, long count)
{
    long i;

    if (tokens == NULL)
        return;
    for (i = 0; i < count; ++i)
        delete[] tokens[i];
    delete[] tokens;
}

// Dromed.exe 0x00639B00
void cIBVariableManager::TokensToStr(char *str, long len, char **tokens, long count)
{
    long i, used = 0, add;

    *str = '\0';
    for (i = 0; i < count; ++i) {
        add = (long)strlen(tokens[i]) + (i ? 1 : 0);
        if (used + add >= len)
            break;
        if (i)
            strcat(str, " ");
        strcat(str, tokens[i]);
        used += add;
    }
}
