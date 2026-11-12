// Thief PPC: x:\prj\tech\libsrc\inputbnd\inpbnd_i.h, the input binder.
//
// The binder turns input into commands. A .bnd file binds controls
// ("w", "mouse1", "f+alt+shift") to commands; a command is either an IB
// variable of the game ("forward", "+jump", "mturn") or anything else,
// which goes to the master process callback (the game's command system).
// "+name" and "-name" set the variable's channel of that control active
// or inactive when the control goes down and up; the active channels of a
// variable are aggregated (largest, or sum) into its value, and its proc
// runs when the value changes. Contexts (bit masks; the game uses 1 for
// game mode and 2 for the editor) have their own input mappers.
//
// Slot order of 1.37 (IInputBinder 0x0C..0x68): 1.37 has no Bind,
// QueryBind, GetVarValue, LoadBndContexted, ContextAssociate or Reset.
#ifndef INPBND_I_H
#define INPBND_I_H

#include "comtools.h"
#include "event.h"

DECLARE_LG_GUID(IID_IInputBinder);

#define GAME_VAR 0
#define USER_VAR 1

#define IBFLAG_USER 0x00000001
#define IBFLAG_ALIAS 0x00000002

// A ui handler (cIBInputMapper::InputBindingHandler).
typedef bool (*tBindHandler)(uiEvent *event, Region *region, void *state);
typedef int (*tTrapBindFilter)(char *control, char *cmd, void *data);
typedef void (*tTrapBindPostFunc)(int bound);

struct _intrnl_var_channel;

// Aggregates a variable's channels into pBuf (IB_VARSTRMAX chars); TRUE
// if one was active.
typedef int (*tBindAggCallback)(struct _intrnl_var_channel **channels, long count, char *buf);
// A variable's proc: its name, its new value, whether its control was
// already down. The master process callback gets whole commands (value
// NULL).
typedef char *(*tBindProcCallback)(char *cmd, char *val, int alreadyDown);

#ifdef __cplusplus
extern "C" {
#endif
int IBMaxActiveAgg(struct _intrnl_var_channel **channels, long count, char *buf);
int IBAddActiveAgg(struct _intrnl_var_channel **channels, long count, char *buf);
#ifdef __cplusplus
}
#endif

#define IB_VARSTRMAX 32
#define IB_VALSTRMAX 64

// 140 bytes; tables of them end with an empty name.
typedef struct _IB_var {
    char name[IB_VARSTRMAX];
    char val[IB_VALSTRMAX];
    ulong flags;
    tBindProcCallback cb;
    tBindAggCallback agg;
    char last_val[IB_VARSTRMAX]; // the binder's
} IB_var;

// A control's channel of a variable (0x30 bytes).
typedef struct _intrnl_var_channel {
    char val[IB_VARSTRMAX];
    long adj_type; // 0 absolute, 1 delta, 2 toggle
    int active;
    short stamp;
    ulong context;
} intrnl_var_channel;

#define MAX_CONTEXTS 32

#ifdef __cplusplus
struct IInputBinder : public IUnknown {
    // Variables and a .bnd file (each may be NULL).
    virtual char *Init(IB_var *vars, char *bndFile) = 0;
    virtual char *Term() = 0;
    virtual void GetHandler(tBindHandler *handler) = 0;
    // The ui event types the binder takes (UI_EVENT_* bits).
    virtual void SetValidEvents(ulong mask) = 0;
    // A binder command ("bind", "echo $var", "+forward", ...).
    virtual char *ProcessCmd(char *cmd) = 0;
    virtual void TrapBind(char *cmd, tTrapBindFilter filter, tTrapBindPostFunc post, void *data) = 0;
    virtual char *Update() = 0;
    // Sends the commands of the controls that are down now.
    virtual void PollAllKeys() = 0;
    virtual void RegisterJoyProcObj(void *proc) = 0;
    // Into each context of the mask (0: the current one); with a prefix
    // only that prefix's lines.
    virtual char *LoadBndFile(char *file, ulong context, char *prefix) = 0;
    virtual char *SaveBndFile(char *file, char *header) = 0;
    virtual int VarSet(IB_var *vars) = 0;
    virtual int VarSetn(IB_var *vars, long count) = 0;
    virtual char *VarUnset(char **names, int user) = 0;
    virtual char *VarUnsetn(char **names, long count, int user) = 0;
    virtual char *VarUnsetAll() = 0;
    // One context bit; poll: send the held controls' commands.
    virtual int SetContext(ulong context, int poll) = 0;
    virtual void GetContext(ulong *context) = 0;
    virtual void SetMasterAggregation(tBindAggCallback agg) = 0;
    virtual void SetMasterProcessCallback(tBindProcCallback proc) = 0;
    // The controls bound to cmd, one per call (buf: 32 chars).
    virtual char *GetControlFromCmdStart(char *cmd, char *buf) = 0;
    virtual char *GetControlFromCmdNext(char *buf) = 0;
    virtual void SetResPath(char *path) = 0;
    // "p+shift+alt" into its controls (at most 4 of 32 chars).
    virtual char *DecomposeControl(char *control, char (*controls)[32], long *count) = 0;
};

// inputbnd.cpp: the binder, added to outer's aggregate.
HRESULT _CreateInputBinder(REFIID id, IInputBinder **binder, IUnknown *outer);
#endif

#endif
