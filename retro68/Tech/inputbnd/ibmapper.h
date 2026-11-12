// Thief PPC: x:\prj\tech\libsrc\inputbnd\ibmapper.h, the input binder's
// input mapper: the controls of one context and the commands bound to
// them, and the ui handler that turns key, mouse and joystick events into
// those commands.
#ifndef IBMAPPER_H
#define IBMAPPER_H

#include "aatree.h"
#include "inpbnd_i.h"
#include "kb.h"

// The joystick's axes before they become commands (registered by the
// game, RegisterJoyProcObj): a dead zone around the middle.
class cIBJoyAxisProcess {
public:
    cIBJoyAxisProcess();
    virtual void ProcessXY(double *x, double *y);
    virtual void ProcessZR(double *z, double *r);

private:
    void ApplyDeadzone(double *x, double *y, double deadzone);

    double m_deadzone_x, m_deadzone_y, m_deadzone_z, m_deadzone_r;
};

// 0xB8 bytes in 1.37.
class cIBInputMapper {
public:
    cIBInputMapper();
    ~cIBInputMapper();

    // tokens[0] the control ("w", "q+alt"), tokens[1] the command; the
    // control in tokens[0] is replaced by its normal form.
    char *Bind(char **tokens);
    // The bound command's variable into *var (32 chars).
    char *Unbind(char *control, char **var);
    // The command bound to control (without " control: ..." when strip),
    // NULL if none.
    char *PeekBind(char *control, int strip);
    // The next control pressed is bound to cmd (the options screen).
    void TrapBind(char *cmd, tTrapBindFilter filter, tTrapBindPostFunc post, void *data);
    static bool StaticTrapHandler(uiEvent *event, Region *region, void *state);
    bool TrapHandler(uiEvent *event);
    char *GetControlFromCmdStart(char *cmd, char *control);
    char *GetControlFromCmdNext(char *control);
    char *SaveBnd(char *file, char *header);
    void PollAllKeys();
    void FlushKeys();
    static bool InputBindingHandler(uiEvent *event, Region *region, void *state);
    char *DecomposeControl(char *control, char (*controls)[32], long *count);
    void StripControl(char *dest, char *cmd);

    int m_context;                 // +0x90: the context bit
    int m_mod_states;              // +0x94: MOD_* below
    cIBJoyAxisProcess *m_joyproc;  // +0x98
    int m_trapping;                // +0x9C
    char *m_bind_cmd;              // +0xA0
    tTrapBindFilter m_filter_cb;   // +0xA4
    tTrapBindPostFunc m_post_cb;   // +0xA8
    ulong m_valid_events;          // +0xAC
    void *m_filter_data;

private:
    int SendButtonCmd(char *control, int down, int mod);
    int ProcessRawKey(short scan, uchar down, int polling);
    char *GetRawControl(short scan, int shifted, int *stripShift);
    int AttachMods(char *control, uchar down, int stripShift);
    int ProcessRawMod(char *mod, uchar down, int general);
    int ProcessCookedKey(short code);
    int ProcessMouseButton(uiMouseEvent *event);
    int ProcessMouseMove(uiMouseEvent *event);
    void StripSendDoubleCmd(char *control, double value);
    int ProcessJoystick(uiJoyEvent *event);
    void RecomposeControl(char *control, char (*controls)[32], long count);

    aatree<char> m_control_binds; // +0x00: control -> "cmd control: <control>"
    char m_misc_str[128];         // +0x10
    char *m_find_cmd;             // +0xB0: GetControlFromCmd*'s command
    char *m_find_cur;             // +0xB4: its last match
};

// The mapper of the current context.
extern cIBInputMapper *g_IB_input_mapper;

// The modifier states (m_mod_states).
#define MOD_CAPS_LOCK 0x004
#define MOD_LSHIFT 0x008
#define MOD_RSHIFT 0x010
#define MOD_SHIFT (MOD_LSHIFT | MOD_RSHIFT)
#define MOD_LCTRL 0x020
#define MOD_RCTRL 0x040
#define MOD_CTRL (MOD_LCTRL | MOD_RCTRL)
#define MOD_LALT 0x080
#define MOD_RALT 0x100
#define MOD_ALT (MOD_LALT | MOD_RALT)

#endif
