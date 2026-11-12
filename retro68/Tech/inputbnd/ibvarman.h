// Thief PPC: x:\prj\tech\libsrc\inputbnd\ibvarman.h, the input binder's
// variable manager: the IB variables, their channels (one per bound
// control) and the command language of the .bnd files.
#ifndef IBVARMAN_H
#define IBVARMAN_H

#include "aatree.h"
#include "inpbnd_i.h"

// A variable as the manager keeps it: the game's IB_var, the channels of
// the controls bound to it (keyed by control name) and the stamp of the
// last "+"/"-" command (0x9E bytes).
struct intrnl_var : public IB_var {
    aatree<intrnl_var_channel> channels;
    short stamp;
};

class cIBVariableManager {
public:
    cIBVariableManager();
    ~cIBVariableManager();

    void Init();
    // Variables until an empty name; alias: they are aliases (IBFLAG_ALIAS).
    int VarSet(IB_var *vars, int alias);
    int VarSet(IB_var *vars, long count, int alias);
    char *VarUnset(char **names, int user);
    char *VarUnset(char **names, long count, int user);
    char *VarUnsetAll();
    // One command line; its error text, an echo, or the master process
    // callback's result.
    char *Cmd(char *cmd, int alreadyDown);
    void SetBndSearchPath(char *path);
    void SetMasterAggregation(tBindAggCallback agg) { m_glob_agg = agg; }
    void SetMasterProcessCallback(tBindProcCallback proc) { m_glob_cb = proc; }
    char *LoadBnd(char *file, char *prefix);

    // The tokens of str (at most 32; alias variables expanded when
    // expandAlias, "$var" always), each its own array.
    char **Tokenize(char *str, long *count, int expandAlias);
    void FreeTokens(char **tokens, long count);
    // Tokens joined with spaces, at most len chars.
    void TokensToStr(char *str, long len, char **tokens, long count);

private:
    char *ProcessCommand(char **tokens, long count, int alreadyDown);
    char *GetVarVal(char *val, char *name);
    char *AddChannel(char **tokens);
    char *SubtractChannel(char *name, char *control);
    intrnl_var_channel *FindContextChannel(intrnl_var *var, char *control);
    void GlueTokens(char *str, char **tokens, long count);

    aatree<intrnl_var> m_vars;
    tBindAggCallback m_glob_agg;
    tBindProcCallback m_glob_cb;
    char m_misc_str[128];
    char *m_bnd_path;
};

extern cIBVariableManager *g_IB_variable_manager;

#endif
