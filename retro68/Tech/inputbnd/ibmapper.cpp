// Thief PPC: x:\prj\tech\libsrc\inputbnd\ibmapper.cpp (Dromed.exe module
// ibmapper.obj), the input mapper.
//
// A control is a name of the table below ("w", "f1", "mouse1",
// "joy_axisx") with up to three modifiers ("q+alt", "end+alt+ctrl+shift";
// the normal form has the key first and the modifiers sorted). A bound
// control keeps "<cmd> control: <control>", so the variable manager knows
// which channel a "+"/"-" command belongs to. A key going down sends the
// command; going up sends it again with "+" and "-" swapped (other
// commands only on the way down). Keys arrive as raw scan codes: the
// unshifted or shifted cooked code of kb_cnv_table names the control, and
// the modifiers held are added, from all of them down to none, until a
// bound control is found. Mouse motion becomes "mouse_axisx"/"mouse_axisy"
// commands with the pointer's way from the middle of the screen, where it
// is put back.

#include <stdio.h>
#include <string.h>

#include "lg.h"
#include "ibmapper.h"
#include "thief_crt.h"
#include "ibvarman.h"

cIBInputMapper *g_IB_input_mapper;

// Dromed.exe 0x007A8BD8: the controls and their codes: a cooked key code
// (0: the name's first character), a mouse event bit, or -1 (only by
// name: modifiers, axes). Names 0x80.. are the code page 437 letters.
struct sInputCode {
    const char *name;
    short code;
};

static const sInputCode kInputCodes[] = {
    { "esc", 27 }, { "pause", 2175 }, { "print_screen", 10295 }, { "scroll_lock", 2118 },
    { "1", 0 }, { "2", 0 }, { "3", 0 }, { "4", 0 }, { "5", 0 }, { "6", 0 }, { "7", 0 }, { "8", 0 }, { "9", 0 },
    { "0", 0 }, { "!", 0 }, { "@", 0 }, { "#", 0 }, { "$", 0 }, { "%", 0 }, { "^", 0 }, { "&", 0 }, { "*", 0 },
    { "(", 0 }, { ")", 0 }, { "a", 0 }, { "b", 0 }, { "c", 0 }, { "d", 0 }, { "e", 0 }, { "f", 0 }, { "g", 0 },
    { "h", 0 }, { "i", 0 }, { "j", 0 }, { "k", 0 }, { "l", 0 }, { "m", 0 }, { "n", 0 }, { "o", 0 }, { "p", 0 },
    { "q", 0 }, { "r", 0 }, { "s", 0 }, { "t", 0 }, { "u", 0 }, { "v", 0 }, { "w", 0 }, { "x", 0 }, { "y", 0 },
    { "z", 0 }, { "`", 0 }, { "-", 0 }, { "=", 0 }, { "[", 0 }, { "]", 0 }, { "\\", 0 }, { ";", 0 }, { "'", 0 },
    { ",", 0 }, { ".", 0 }, { "/", 0 }, { "~", 0 }, { "_", 0 }, { "+", 0 }, { "{", 0 }, { "}", 0 }, { "|", 0 },
    { ":", 0 }, { "quote", 34 }, { "<", 0 }, { ">", 0 }, { "?", 0 },
    { "\x81", 0 }, { "\x82", 0 }, { "\x80", 0 }, { "\x83", 0 }, { "\x84", 0 }, { "\x85", 0 }, { "\x86", 0 },
    { "\x87", 0 }, { "\x88", 0 }, { "\x89", 0 }, { "\x8A", 0 }, { "\x8B", 0 }, { "\x8C", 0 }, { "\x8D", 0 },
    { "\x93", 0 }, { "\x94", 0 }, { "\x95", 0 }, { "\x96", 0 }, { "\x97", 0 }, { "\x98", 0 },
    { "super_2", 253 }, { "\xE1", 0 },
    { "f1", 2107 }, { "f2", 2108 }, { "f3", 2109 }, { "f4", 2110 }, { "f5", 2111 }, { "f6", 2112 },
    { "f7", 2113 }, { "f8", 2114 }, { "f9", 2115 }, { "f10", 2116 }, { "f11", 2135 }, { "f12", 2136 },
    { "backspace", 8 }, { "tab", 9 }, { "enter", 13 }, { "space", 32 },
    { "ins", 10322 }, { "del", 10323 }, { "home", 10311 }, { "end", 10319 }, { "pgup", 10313 },
    { "pgdn", 10321 }, { "up", 10312 }, { "down", 10320 }, { "left", 10315 }, { "right", 10317 },
    { "keypad_ins", 2130 }, { "keypad_del", 2131 }, { "keypad_end", 2127 }, { "keypad_down", 2128 },
    { "keypad_pgdn", 2129 }, { "keypad_left", 2123 }, { "keypad_center", 2124 }, { "keypad_right", 2125 },
    { "keypad_home", 2119 }, { "keypad_up", 2120 }, { "keypad_pgup", 2121 }, { "keypad_slash", 8239 },
    { "keypad_star", 8234 }, { "keypad_minus", 8237 }, { "keypad_plus", 8235 }, { "keypad_enter", 8205 },
    { "alt", -1 }, { "ctrl", -1 }, { "shift", -1 }, { "lalt", -1 }, { "lctrl", -1 }, { "lshift", -1 },
    { "ralt", -1 }, { "rctrl", -1 }, { "rshift", -1 },
    { "mouse1", 2 }, { "mouse2", 8 }, { "mouse3", 32 }, { "mouse4", -1 },
    { "mousesingle1", 1024 }, { "mousesingle2", 2048 }, { "mousesingle3", 4096 }, { "mousesingle4", -1 },
    { "mousedouble1", 128 }, { "mousedouble2", 256 }, { "mousedouble3", 512 }, { "mousedouble4", -1 },
    { "mouse_axisx", -1 }, { "mouse_axisy", -1 }, { "mouse_axisz", -1 },
    { "joy1", 0 }, { "joy2", 0 }, { "joy3", 0 }, { "joy4", 0 }, { "joy5", 0 }, { "joy6", 0 }, { "joy7", 0 },
    { "joy8", 0 }, { "joy9", 0 }, { "joy10", 0 }, { "joy11", 0 }, { "joy12", 0 }, { "joy13", 0 },
    { "joy14", 0 }, { "joy15", 0 }, { "joy16", 0 }, { "joy17", 0 }, { "joy18", 0 }, { "joy19", 0 },
    { "joy20", 0 }, { "joy21", 0 }, { "joy22", 0 }, { "joy23", 0 }, { "joy24", 0 }, { "joy25", 0 },
    { "joy26", 0 }, { "joy27", 0 }, { "joy28", 0 }, { "joy29", 0 }, { "joy30", 0 },
    { "joy_axisx", -1 }, { "joy_axisy", -1 }, { "joy_axisz", -1 }, { "joy_axisr", -1 },
    { "joy_hataxisx", -1 }, { "joy_hataxisy", -1 }, { "joy_hatup", -1 }, { "joy_hatdn", -1 },
    { "joy_hatrt", -1 }, { "joy_hatlt", -1 },
    { NULL, 0 },
};

// The modifiers as they are appended (Dromed.exe 0x007A90A8): any, left,
// right of shift, ctrl and alt.
static const char *const kMods[3][3] = {
    { "+shift", "+lshift", "+rshift" },
    { "+ctrl", "+lctrl", "+rctrl" },
    { "+alt", "+lalt", "+ralt" },
};

// Shared by the mappers of all contexts (Dromed.exe 0x00AA65B0..).
static aatree<short> s_input_codes;       // name -> code
static aatree<char> s_input_controls[3];  // "%d" code -> name: keys, mouse, joystick
static aatree<uchar> s_input_down;        // control -> held
static ushort s_shift_to_scan[KB_CNV_TBLSIZE]; // character -> scan code (shifted)
static int s_valid_mods[3][3];            // AttachMods' modifier fields
static short s_trap_mouse_x, s_trap_mouse_y;
static int s_trap_handler_id;

// Dromed.exe 0x0063B3E0
cIBInputMapper::cIBInputMapper()
    : m_context(0), m_mod_states(0), m_joyproc(NULL), m_trapping(FALSE), m_bind_cmd(NULL), m_filter_cb(NULL),
      m_post_cb(NULL), m_valid_events(0xFFFFFFFF), m_filter_data(NULL), m_find_cmd(NULL), m_find_cur(NULL)
{
    const sInputCode *input;
    char codeStr[16];
    short *code;
    char *name;
    int i, scan;

    m_misc_str[0] = '\0';
    if (s_input_codes.GetNumNodes() == 0)
        for (input = kInputCodes; input->name != NULL; ++input) {
            code = new short;
            *code = input->code != 0 ? input->code : (short)(uchar)input->name[0];
            s_input_codes.Add(input->name, code);
            name = new char[strlen(input->name) + 1];
            strcpy(name, input->name);
            sprintf(codeStr, "%d", *code);
            if (strncmp("mouse", name, 5) == 0)
                s_input_controls[1].Add(codeStr, name);
            else if (strncmp("joy", name, 3) == 0)
                s_input_controls[2].Add(codeStr, name);
            else
                s_input_controls[0].Add(codeStr, name);
        }
    // The scan code that types a character shifted (for a key whose
    // shifted character has a control of its own, AttachMods falls back to
    // the unshifted key's).
    for (i = 0; i < KB_CNV_TBLSIZE; ++i) {
        s_shift_to_scan[i] = 0;
        for (scan = 0; scan < KB_CNV_TBLSIZE; ++scan)
            if ((char)i == (char)kb_cnv_table[scan][1]) {
                s_shift_to_scan[i] = (ushort)scan;
                break;
            }
    }
    g_IB_input_mapper = this;
}

// Dromed.exe 0x0063B8E0
cIBInputMapper::~cIBInputMapper()
{
    delete[] m_find_cmd;
    m_control_binds.DeleteAll(TRUE);
}

// Dromed.exe 0x0063B960
char *cIBInputMapper::Bind(char **tokens)
{
    char controls[4][32];
    long count;
    char *result, *cmd;

    result = DecomposeControl(tokens[0], controls, &count);
    if (result != NULL)
        return result;
    RecomposeControl(m_misc_str, controls, count);
    delete[] tokens[0];
    tokens[0] = new char[strlen(m_misc_str) + 1];
    strcpy(tokens[0], m_misc_str);
    if (m_control_binds.Find(m_misc_str) == NULL) {
        m_control_binds.Add(m_misc_str, NULL);
        s_input_down.Add(m_misc_str, new uchar[1]());
    }
    cmd = new char[strlen(tokens[1]) + strlen(" control: ") + strlen(m_misc_str) + 1];
    strcpy(cmd, tokens[1]);
    strcat(cmd, " control: ");
    strcat(cmd, m_misc_str);
    m_control_binds.ChangeInfo(m_misc_str, cmd);
    return NULL;
}

// Dromed.exe 0x0063BDF0
char *cIBInputMapper::Unbind(char *control, char **var)
{
    char controls[4][32];
    long count, ntokens;
    char *result, *cmd, **tokens;

    (*var)[0] = '\0';
    result = DecomposeControl(control, controls, &count);
    if (result != NULL)
        return result;
    RecomposeControl(m_misc_str, controls, count);
    cmd = m_control_binds.Find(m_misc_str);
    if (cmd == NULL)
        return NULL;
    tokens = g_IB_variable_manager->Tokenize(cmd, &ntokens, TRUE);
    strcpy(*var, tokens[0] + (tokens[0][0] == '+' || tokens[0][0] == '-'));
    m_control_binds.Delete(m_misc_str, TRUE, NULL);
    s_input_down.Delete(m_misc_str, TRUE, NULL);
    g_IB_variable_manager->FreeTokens(tokens, ntokens);
    return NULL;
}

// Dromed.exe 0x0063C200
char *cIBInputMapper::PeekBind(char *control, int strip)
{
    char controls[4][32];
    long count;
    char *result, *cmd;

    result = DecomposeControl(control, controls, &count);
    if (result != NULL)
        return result;
    RecomposeControl(m_misc_str, controls, count);
    cmd = m_control_binds.Find(m_misc_str);
    if (cmd == NULL)
        return NULL;
    if (strip)
        StripControl(m_misc_str, cmd);
    else
        strcpy(m_misc_str, cmd);
    return m_misc_str;
}

// Dromed.exe 0x0063C310: the pointer is hidden and put back afterwards.
void cIBInputMapper::TrapBind(char *cmd, tTrapBindFilter filter, tTrapBindPostFunc post, void *data)
{
    uiSlab *slab;

    if (m_trapping)
        return;
    m_trapping = TRUE;
    mouse_get_xy(&s_trap_mouse_x, &s_trap_mouse_y);
    uiHideMouse(NULL);
    uiGetCurrentSlab(&slab);
    uiInstallRegionHandler(slab->creg, UI_EVENT_KBD_RAW | UI_EVENT_MOUSE | UI_EVENT_JOY, StaticTrapHandler, NULL,
                           &s_trap_handler_id);
    m_bind_cmd = cmd;
    m_filter_cb = filter;
    m_post_cb = post;
    m_filter_data = data;
    m_mod_states = 0;
}

// Dromed.exe 0x0063C3C0
bool cIBInputMapper::StaticTrapHandler(uiEvent *event, Region *region, void *state)
{
    return g_IB_input_mapper->TrapHandler(event);
}

// Dromed.exe 0x0063C3E0: the first key (with the modifiers held), mouse
// button or joystick button or hat; a modifier alone when it is let go.
bool cIBInputMapper::TrapHandler(uiEvent *event)
{
    char control[128], buf[32], cmd[128], **tokens, *name;
    uiSlab *slab;
    long ntokens;
    int mask, stripShift, bound;

    control[0] = '\0';
    switch (event->type) {
    case UI_EVENT_KBD_RAW: {
        uiRawKeyEvent *key = (uiRawKeyEvent *)event;
        int shifted = ((m_mod_states & MOD_CAPS_LOCK) != 0) ^ ((m_mod_states & MOD_SHIFT) != 0);

        switch (key->scancode) {
        case 0x1D:
        case 0x9D:
            mask = MOD_CTRL;
            break;
        case 0x2A:
        case 0x36:
            mask = MOD_SHIFT;
            break;
        case 0x38:
        case 0xB8:
            mask = MOD_ALT;
            break;
        default:
            mask = 0;
            break;
        }
        name = GetRawControl(key->scancode, shifted, &stripShift);
        if (name == NULL && mask == 0)
            return TRUE;
        if (key->action != KBS_UP) {
            m_mod_states |= mask;
            return TRUE;
        }
        if (mask != 0) {
            if (m_mod_states & MOD_LALT)
                strcpy(control, "alt");
            else if (m_mod_states & MOD_LCTRL)
                strcpy(control, "ctrl");
            else if (m_mod_states & MOD_LSHIFT)
                strcpy(control, "shift");
        } else {
            strcpy(control, name);
            if (m_mod_states & MOD_LALT)
                strcat(control, "+alt");
            if (m_mod_states & MOD_LCTRL)
                strcat(control, "+ctrl");
            if ((m_mod_states & MOD_LSHIFT) && !stripShift)
                strcat(control, "+shift");
        }
        break;
    }
    case UI_EVENT_MOUSE:
        if (event->subtype == 0)
            return TRUE;
        sprintf(buf, "%d", event->subtype);
        name = s_input_controls[1].Find(buf);
        if (name == NULL)
            return TRUE;
        strcpy(control, name);
        break;
    case UI_EVENT_JOY: {
        uiJoyEvent *joy = (uiJoyEvent *)event;

        if (joy->action == 3) {
            sprintf(control, "joy%d", joy->joynum + 1);
            break;
        }
        if (joy->joynum != 2)
            return TRUE;
        if (joy->joypos.y == 1)
            strcpy(control, "joy_hatup");
        else if (joy->joypos.y == -1)
            strcpy(control, "joy_hatdn");
        else if (joy->joypos.x == -1)
            strcpy(control, "joy_hatlt");
        else if (joy->joypos.x == 1)
            strcpy(control, "joy_hatrt");
        else
            return TRUE;
        break;
    }
    default:
        return TRUE;
    }
    bound = FALSE;
    if (m_filter_cb == NULL || m_filter_cb(control, m_bind_cmd, m_filter_data)) {
        bound = TRUE;
        sprintf(cmd, "bind %s ", control);
        tokens = g_IB_variable_manager->Tokenize(m_bind_cmd, &ntokens, FALSE);
        g_IB_variable_manager->FreeTokens(tokens, ntokens);
        if (ntokens <= 1)
            strcat(cmd, m_bind_cmd);
        else {
            strcat(cmd, "\"");
            strcat(cmd, m_bind_cmd);
            strcat(cmd, "\"");
        }
        g_IB_variable_manager->Cmd(cmd, FALSE);
    }
    m_trapping = FALSE;
    uiShowMouse(NULL);
    mouse_put_xy(s_trap_mouse_x, s_trap_mouse_y);
    uiGetCurrentSlab(&slab);
    uiRemoveRegionHandler(slab->creg, s_trap_handler_id);
    m_mod_states = 0;
    if (m_post_cb != NULL)
        m_post_cb(bound);
    return TRUE;
}

// Dromed.exe 0x0063CB20: the controls whose command (without its control)
// is cmd, in the order of the controls' names.
char *cIBInputMapper::GetControlFromCmdStart(char *cmd, char *control)
{
    delete[] m_find_cmd;
    m_find_cmd = new char[strlen(cmd) + 1];
    strcpy(m_find_cmd, cmd);
    m_control_binds.ResetVisited(NULL);
    m_find_cur = NULL;
    return GetControlFromCmdNext(control);
}

// Dromed.exe 0x0063CCE0
char *cIBInputMapper::GetControlFromCmdNext(char *control)
{
    char key[32], stripped[32];
    char *cmd;

    if (m_find_cmd == NULL)
        return NULL;
    for (;;) {
        cmd = m_control_binds.GetNextInOrder(key);
        if (cmd == NULL)
            break;
        StripControl(stripped, cmd);
        if (strcmp(stripped, m_find_cmd) == 0)
            break;
    }
    if (cmd == NULL) {
        control[0] = '\0';
        return NULL;
    }
    m_find_cur = cmd;
    strcpy(control, key);
    return control;
}

// Dromed.exe 0x0063CE50
char *cIBInputMapper::SaveBnd(char *file, char *header)
{
    char key[64], **tokens;
    char *cmd;
    long ntokens;
    FILE *out;

    out = fopen(file, "w");
    if (out == NULL)
        return (char *)"Error opening file";
    if (header != NULL)
        fprintf(out, "%s\n\n", header);
    m_control_binds.ResetVisited(NULL);
    while ((cmd = m_control_binds.GetNextInOrder(key)) != NULL) {
        if (cmd[0] == '\0')
            continue;
        StripControl(m_misc_str, cmd);
        tokens = g_IB_variable_manager->Tokenize(m_misc_str, &ntokens, FALSE);
        g_IB_variable_manager->FreeTokens(tokens, ntokens);
        if (ntokens <= 1)
            fprintf(out, "bind %s %s\n", key, m_misc_str);
        else
            fprintf(out, "bind %s \"%s\"\n", key, m_misc_str);
    }
    fclose(out);
    return NULL;
}

// Dromed.exe 0x0063CFF0: the commands of the keys held now.
void cIBInputMapper::PollAllKeys()
{
    int scan;

    FlushKeys();
    for (scan = 0; scan < KB_CNV_TBLSIZE; ++scan)
        ProcessRawKey((short)scan, kb_state((uchar)scan), TRUE);
}

// Dromed.exe 0x0063D020: the keyboard queue emptied, every control up.
void cIBInputMapper::FlushKeys()
{
    uchar *down;

    kb_flush();
    s_input_down.ResetVisited(NULL);
    while ((down = s_input_down.GetNextInOrder(NULL)) != NULL)
        *down = 0;
}

// Dromed.exe 0x0063D0F0: the ui handler (the event types allowed by
// SetValidEvents).
bool cIBInputMapper::InputBindingHandler(uiEvent *event, Region *region, void *state)
{
    ulong valid = g_IB_input_mapper->m_valid_events;

    switch (event->type) {
    case UI_EVENT_KBD_RAW:
        if (valid & UI_EVENT_KBD_RAW)
            return g_IB_input_mapper->ProcessRawKey(event->subtype, (uchar)event->data[0], FALSE) != 0;
        break;
    case UI_EVENT_KBD_COOKED:
        if (valid & UI_EVENT_KBD_COOKED)
            return g_IB_input_mapper->ProcessCookedKey(event->subtype) != 0;
        break;
    case UI_EVENT_MOUSE:
        if (valid & UI_EVENT_MOUSE)
            return g_IB_input_mapper->ProcessMouseButton((uiMouseEvent *)event) != 0;
        break;
    case UI_EVENT_MOUSE_MOVE:
        if (valid & UI_EVENT_MOUSE_MOVE)
            return g_IB_input_mapper->ProcessMouseMove((uiMouseEvent *)event) != 0;
        break;
    case UI_EVENT_JOY:
        if (valid & UI_EVENT_JOY)
            return g_IB_input_mapper->ProcessJoystick((uiJoyEvent *)event) != 0;
        break;
    }
    return FALSE;
}

// Dromed.exe 0x0063D1B0: the control's command when it goes down; when
// it comes up, a "+"/"-" command with the sign swapped. The modifiers
// themselves (mod) keep m_mod_states; caps lock toggles and sends
// "shift". TRUE if the control is bound.
int cIBInputMapper::SendButtonCmd(char *control, int down, int mod)
{
    uchar *already = control != NULL ? s_input_down.Find(control) : NULL;
    char *cmd = control != NULL ? m_control_binds.Find(control) : NULL;
    int result = TRUE, mask = 0;

    if (!down) {
        if (already != NULL)
            *already = 0;
        if (cmd == NULL)
            result = FALSE;
        else if (cmd[0] == '+') {
            cmd[0] = '-';
            g_IB_variable_manager->Cmd(cmd, FALSE);
            cmd[0] = '+';
        } else if (cmd[0] == '-') {
            cmd[0] = '+';
            g_IB_variable_manager->Cmd(cmd, FALSE);
            cmd[0] = '-';
        }
    } else {
        if (cmd != NULL)
            g_IB_variable_manager->Cmd(cmd, already != NULL ? *already : FALSE);
        result = cmd != NULL;
        if (already != NULL)
            *already = 1;
    }
    if (mod) {
        if (strcmp("shift", control) == 0)
            mask = MOD_SHIFT;
        else if (strcmp("lshift", control) == 0)
            mask = MOD_LSHIFT;
        else if (strcmp("rshift", control) == 0)
            mask = MOD_RSHIFT;
        else if (strcmp("alt", control) == 0)
            mask = MOD_ALT;
        else if (strcmp("lalt", control) == 0)
            mask = MOD_LALT;
        else if (strcmp("ralt", control) == 0)
            mask = MOD_RALT;
        else if (strcmp("ctrl", control) == 0)
            mask = MOD_CTRL;
        else if (strcmp("lctrl", control) == 0)
            mask = MOD_LCTRL;
        else if (strcmp("caps_lock", control) == 0) {
            m_mod_states ^= MOD_CAPS_LOCK;
            SendButtonCmd((char *)"shift", (m_mod_states & MOD_CAPS_LOCK) != 0, FALSE);
        }
        if (down)
            m_mod_states |= mask;
        else
            m_mod_states &= ~mask;
    }
    return result;
}

// Dromed.exe 0x0063D660: the modifier keys (a modifier held does not
// repeat; caps lock when it comes up, not while polling), else the key's
// control with its modifiers. A held key's second "down" (the key's
// repeat) counts as up for the down state.
int cIBInputMapper::ProcessRawKey(short scan, uchar down, int polling)
{
    int stripShift;
    char *control;
    uchar *held;

    switch (scan) {
    case 0x1D:
        if ((m_mod_states & MOD_LCTRL) && down)
            return 0;
        return ProcessRawMod((char *)"lctrl", down, FALSE);
    case 0x9D:
        if ((m_mod_states & MOD_RCTRL) && down)
            return 0;
        return ProcessRawMod((char *)"rctrl", down, FALSE);
    case 0x2A:
        if ((m_mod_states & MOD_CAPS_LOCK) || ((m_mod_states & MOD_LSHIFT) && down))
            return 0;
        return ProcessRawMod((char *)"lshift", down, FALSE);
    case 0x36:
        if ((m_mod_states & MOD_CAPS_LOCK) || ((m_mod_states & MOD_RSHIFT) && down))
            return 0;
        return ProcessRawMod((char *)"rshift", down, FALSE);
    case 0x38:
        if ((m_mod_states & MOD_LALT) && down)
            return 0;
        return ProcessRawMod((char *)"lalt", down, FALSE);
    case 0xB8:
        if ((m_mod_states & MOD_RALT) && down)
            return 0;
        return ProcessRawMod((char *)"ralt", down, FALSE);
    case 0x3A:
        if (!(m_mod_states & MOD_SHIFT) && !down && !polling)
            return ProcessRawMod((char *)"caps_lock", 0, TRUE);
        return 0;
    default:
        control = GetRawControl(scan, ((m_mod_states & MOD_CAPS_LOCK) != 0) ^ ((m_mod_states & MOD_SHIFT) != 0),
                                &stripShift);
        if (control == NULL)
            return 0;
        held = s_input_down.Find(control);
        if (held != NULL)
            *held = *held != 0 ? 0 : down;
        return AttachMods(control, down, stripShift);
    }
}

// Dromed.exe 0x0063D9C0: the control of a scan code. Shifted, letters
// stay lower case and the key's shifted character is named (Shift is then
// not added, stripShift), unless it has the same code. Keypad keys
// (num lock) and other special keys are named by the scan code.
char *cIBInputMapper::GetRawControl(short scan, int shifted, int *stripShift)
{
    ushort unshifted = kb_cnv_table[scan][0], cnv = shifted ? kb_cnv_table[scan][1] : unshifted;
    char codeStr[32];

    *stripShift = FALSE;
    if (shifted) {
        if (!(cnv & CNV_SPECIAL) && (cnv & 0xFF) >= 'A' && (cnv & 0xFF) <= 'Z')
            cnv += 'a' - 'A';
        else if (cnv != unshifted && !(cnv & CNV_NUM) && (uchar)cnv != '\t')
            *stripShift = TRUE;
    }
    if (cnv & CNV_NUM)
        cnv = scan | CNV_SPECIAL;
    else
        cnv &= 0x28FF;
    sprintf(codeStr, "%d", cnv);
    return s_input_controls[0].Find(codeStr);
}

// Dromed.exe 0x0063DB30: the key with the modifiers held, all of them
// first ("x+alt+ctrl+shift", the general and the left/right names), then
// each modifier left out in turn (shift first), the key alone last. Going
// down, the first bound one is sent; going up, every held one. Without
// Shift a shifted character falls back to its unshifted key.
int cIBInputMapper::AttachMods(char *control, uchar down, int stripShift)
{
    char final[64];
    int capsShift = (m_mod_states & MOD_CAPS_LOCK) != 0;
    int loops[3], i, s, c, a, mask, curMask, result, dummy, j;
    short *code;
    char *unshifted;

    s_valid_mods[0][0] = !stripShift && capsShift != ((m_mod_states & MOD_SHIFT) != 0);
    s_valid_mods[0][1] = !stripShift && capsShift != ((m_mod_states & MOD_LSHIFT) != 0);
    s_valid_mods[0][2] = !stripShift && capsShift != ((m_mod_states & MOD_RSHIFT) != 0);
    s_valid_mods[1][0] = (m_mod_states & MOD_CTRL) != 0;
    s_valid_mods[1][1] = (m_mod_states & MOD_LCTRL) != 0;
    s_valid_mods[1][2] = (m_mod_states & MOD_RCTRL) != 0;
    s_valid_mods[2][0] = (m_mod_states & MOD_ALT) != 0;
    s_valid_mods[2][1] = (m_mod_states & MOD_LALT) != 0;
    s_valid_mods[2][2] = (m_mod_states & MOD_RALT) != 0;
    mask = 0;
    for (i = 0; i < 3; ++i) {
        mask |= s_valid_mods[i][0] << i;
        loops[i] = s_valid_mods[i][0] ? 3 : 1;
    }
    for (i = 0; i < 3; ++i) {
        if (i == 0) {
            if (capsShift != ((m_mod_states & MOD_SHIFT) != 0))
                break;
        } else if (s_valid_mods[i][0])
            break;
    }
    for (;;) {
        if (i > 2)
            return SendButtonCmd(control, down, FALSE);
        for (s = 0; s < loops[0]; ++s)
            for (c = 0; c < loops[1]; ++c)
                for (a = 0; a < loops[2]; ++a) {
                    curMask = s_valid_mods[0][s] | s_valid_mods[1][c] << 1 | s_valid_mods[2][a] << 2;
                    if (curMask != mask)
                        continue;
                    strcpy(final, control);
                    if (s_valid_mods[2][a])
                        strcat(final, kMods[2][a]);
                    if (s_valid_mods[1][c])
                        strcat(final, kMods[1][c]);
                    if (s_valid_mods[0][s])
                        strcat(final, kMods[0][s]);
                    if (!down || s_input_down.Find(final) != NULL) {
                        result = SendButtonCmd(final, down, FALSE);
                        if (down)
                            return result;
                    }
                }
        for (j = 0; j < 3; ++j)
            s_valid_mods[i][j] = FALSE;
        if (stripShift && i == 0) {
            code = s_input_codes.Find(control);
            unshifted = GetRawControl(s_shift_to_scan[(uchar)*code], FALSE, &dummy);
            if (unshifted != NULL)
                control = unshifted;
        }
        for (++i; i < 3 && !s_valid_mods[i][0]; ++i)
            ;
        ++i;
    }
}

// Dromed.exe 0x0063E0C0: a left or right modifier also sends the general
// one ("lshift" then "shift") unless the other side is held; going up,
// the controls held with this modifier come up as well.
int cIBInputMapper::ProcessRawMod(char *mod, uchar down, int general)
{
    char name[16], key[64], controls[4][32];
    uchar *held;
    long count;
    int i;

    strcpy(name, mod);
    if (!general) {
        name[0] = name[0] == 'r' ? 'l' : 'r';
        held = s_input_down.Find(name);
        if (held == NULL || *held == 0)
            ProcessRawMod(name + 1, down, TRUE);
        name[0] = name[0] == 'r' ? 'l' : 'r';
    }
    SendButtonCmd(name, down, TRUE);
    if (strcmp(name, "caps_lock") == 0)
        return 0;
    m_control_binds.ResetVisited(NULL);
    if (down)
        return 0;
    while (m_control_binds.GetNextInOrder(key) != NULL) {
        held = s_input_down.Find(key);
        if (held == NULL || *held == 0)
            continue;
        DecomposeControl(key, controls, &count);
        for (i = 0; i < count; ++i)
            if (strcmp(controls[i], name) == 0) {
                SendButtonCmd(key, FALSE, FALSE);
                break;
            }
    }
    return 0;
}

// Dromed.exe 0x0063E430: a cooked key with its modifier flags.
int cIBInputMapper::ProcessCookedKey(short code)
{
    ushort key = (ushort)code & 0xE8FF;
    int upper = FALSE;
    char control[36], *name;

    if (key > 0x40 && key < 0x5B) {
        key += 'a' - 'A';
        upper = TRUE;
    }
    sprintf(control, "%d", key);
    name = s_input_controls[0].Find(control);
    if (name == NULL)
        return 0;
    strcpy(control, name);
    if ((code & KB_FLAG_ALT) == KB_FLAG_ALT)
        strcat(control, "+alt");
    if ((code & KB_FLAG_CTRL) == KB_FLAG_CTRL)
        strcat(control, "+ctrl");
    if ((code & KB_FLAG_SHIFT) == KB_FLAG_SHIFT || upper)
        strcat(control, "+shift");
    return SendButtonCmd(control, (code & KB_FLAG_DOWN) != 0, FALSE);
}

// Dromed.exe 0x0063E610: each button bit of the event: a "down" bit names
// its control, an "up" bit (the next bit) its button's. 1.37 sends the last
// control once more at the end when no bit's command was bound.
int cIBInputMapper::ProcessMouseButton(uiMouseEvent *event)
{
    char codeStr[32], *control = NULL;
    int bit, down = TRUE;

    if (event->action == 0)
        return 0;
    for (bit = 0; bit < 16; ++bit) {
        if (!(event->action & (1 << bit)))
            continue;
        sprintf(codeStr, "%d", 1 << bit);
        control = s_input_controls[1].Find(codeStr);
        if (control != NULL) {
            down = TRUE;
            if (SendButtonCmd(control, TRUE, FALSE))
                return 1;
        } else {
            down = FALSE;
            sprintf(codeStr, "%d", (1 << bit) >> 1);
            control = s_input_controls[1].Find(codeStr);
            if (control != NULL && SendButtonCmd(control, FALSE, FALSE))
                return 1;
        }
    }
    return control != NULL ? SendButtonCmd(control, down, FALSE) : 0;
}

// Dromed.exe 0x0063E850: the pointer's way from the middle of the screen
// (clamped to it; y up) as the value of the commands bound to
// "mouse_axisx" and "mouse_axisy"; the pointer goes back to the middle
// without a motion event.
int cIBInputMapper::ProcessMouseMove(uiMouseEvent *event)
{
    char value[32];
    short width, height, x, y;
    uchar mask = mouseMask;
    char *cmd;

    uiStandInScreenSize(&width, &height);
    mouseMask &= 0xFE;
    mouse_put_xy(width >> 1, height >> 1);
    mouseMask = mask;
    x = event->pos.x < 0 ? 0 : event->pos.x > width ? width : event->pos.x;
    y = event->pos.y < 0 ? 0 : event->pos.y > height ? height : event->pos.y;
    cmd = m_control_binds.Find("mouse_axisx");
    if (cmd != NULL) {
        StripControl(m_misc_str, cmd);
        sprintf(value, " %8.8f", (double)(x - (width >> 1)));
        strcat(m_misc_str, value);
        g_IB_variable_manager->Cmd(m_misc_str, FALSE);
    }
    cmd = m_control_binds.Find("mouse_axisy");
    if (cmd != NULL) {
        StripControl(m_misc_str, cmd);
        sprintf(value, " %8.8f", (double)-(float)(y - (height >> 1)));
        strcat(m_misc_str, value);
        g_IB_variable_manager->Cmd(m_misc_str, FALSE);
    }
    return 0;
}

// Dromed.exe 0x0063EB10
void cIBInputMapper::StripSendDoubleCmd(char *control, double value)
{
    char str[32], final[128];
    char *cmd = m_control_binds.Find(control);

    if (cmd == NULL)
        return;
    sprintf(str, " %8.8f", value);
    StripControl(final, cmd);
    strcat(final, str);
    g_IB_variable_manager->Cmd(final, FALSE);
}

// Dromed.exe 0x0063EE50
static double ShortScaleDouble(short value)
{
    return value < 0 ? value / 32768.0 : value / 32767.0;
}

// Dromed.exe 0x0063EC30: buttons (action 1 up, 3 down), the two sticks
// (joynum 0: x/y, 1: z/r) through the axis process, the hat (2).
int cIBInputMapper::ProcessJoystick(uiJoyEvent *event)
{
    char control[32];
    double a, b;

    if (event->action == 1 || event->action == 3) {
        sprintf(control, "joy%d", event->joynum + 1);
        return SendButtonCmd(control, event->action == 3, FALSE);
    }
    if (event->action != 0)
        return 1;
    switch (event->joynum) {
    case 0:
        a = ShortScaleDouble(event->joypos.x);
        b = ShortScaleDouble(event->joypos.y);
        if (m_joyproc != NULL)
            m_joyproc->ProcessXY(&a, &b);
        StripSendDoubleCmd((char *)"joy_axisx", a);
        StripSendDoubleCmd((char *)"joy_axisy", b);
        break;
    case 1:
        a = ShortScaleDouble(event->joypos.x);
        b = ShortScaleDouble(event->joypos.y);
        if (m_joyproc != NULL)
            m_joyproc->ProcessZR(&b, &a);
        StripSendDoubleCmd((char *)"joy_axisz", b);
        StripSendDoubleCmd((char *)"joy_axisr", a);
        break;
    case 2:
        if (event->joypos.y == 1)
            SendButtonCmd((char *)"joy_hatup", TRUE, FALSE);
        else if (event->joypos.y == -1)
            SendButtonCmd((char *)"joy_hatdn", TRUE, FALSE);
        else {
            SendButtonCmd((char *)"joy_hatup", FALSE, FALSE);
            SendButtonCmd((char *)"joy_hatdn", FALSE, FALSE);
        }
        if (event->joypos.x == -1)
            SendButtonCmd((char *)"joy_hatlt", TRUE, FALSE);
        else if (event->joypos.x == 1)
            SendButtonCmd((char *)"joy_hatrt", TRUE, FALSE);
        else {
            SendButtonCmd((char *)"joy_hatlt", FALSE, FALSE);
            SendButtonCmd((char *)"joy_hatrt", FALSE, FALSE);
        }
        break;
    }
    return 1;
}

static int IsModifier(const char *control)
{
    return strcmp(control, "alt") == 0 || strcmp(control, "ctrl") == 0 || strcmp(control, "shift") == 0;
}

// Dromed.exe 0x0063EE70: "key+mod+mod" into its controls (at most four;
// a '+' right at a control's start is the '+' key), the key first and
// the modifiers sorted; every control must be known.
char *cIBInputMapper::DecomposeControl(char *control, char (*controls)[32], long *count)
{
    char parts[4][32], tmp[32];
    int n = 0, len = 0, key = -1, i, j, cmp;

    *count = 0;
    for (; *control != '\0'; ++control) {
        if (*control == '+' && len != 0) {
            parts[n][len] = '\0';
            if (++n == 4)
                return (char *)"Invalid input control";
            len = 0;
            continue;
        }
        if (len < 31)
            parts[n][len++] = *control;
    }
    parts[n][len] = '\0';
    ++n;
    for (i = 0; i < n; ++i)
        if (!IsModifier(parts[i])) {
            if (key >= 0)
                return (char *)"Multiple non-modifier controls are not allowed";
            key = i;
        }
    if (n > 1 && key < 0)
        return (char *)"A non-modifier control is needed in compound bindings";
    if (key > 0) {
        strcpy(tmp, parts[0]);
        strcpy(parts[0], parts[key]);
        strcpy(parts[key], tmp);
    }
    for (i = 1; i < n; ++i)
        for (j = i + 1; j < n; ++j) {
            cmp = strcmp(parts[i], parts[j]);
            if (cmp == 0)
                return (char *)"Duplicate modifier";
            if (cmp > 0) {
                strcpy(tmp, parts[i]);
                strcpy(parts[i], parts[j]);
                strcpy(parts[j], tmp);
            }
        }
    for (i = 0; i < n; ++i)
        strcpy(controls[i], parts[i]);
    *count = n;
    for (i = n - 1; i >= 0; --i)
        if (s_input_codes.Find(controls[i]) == NULL)
            return (char *)"Invalid input control";
    return NULL;
}

// Dromed.exe 0x0063F260
void cIBInputMapper::RecomposeControl(char *control, char (*controls)[32], long count)
{
    long i;

    control[0] = '\0';
    for (i = 0; i < count; ++i) {
        if (i != 0)
            strcat(control, "+");
        strcat(control, controls[i]);
    }
}

// Dromed.exe 0x0063F2E0: the command without its " control: <control>".
void cIBInputMapper::StripControl(char *dest, char *cmd)
{
    char **tokens;
    long count;

    dest[0] = '\0';
    if (cmd == NULL)
        return;
    tokens = g_IB_variable_manager->Tokenize(cmd, &count, FALSE);
    if (count >= 3 && strcmp("control:", tokens[count - 2]) == 0)
        g_IB_variable_manager->TokensToStr(dest, 128, tokens, count - 2);
    else
        strcpy(dest, cmd);
    g_IB_variable_manager->FreeTokens(tokens, count);
}

// Dromed.exe 0x0063F3C0
cIBJoyAxisProcess::cIBJoyAxisProcess() : m_deadzone_x(0), m_deadzone_y(0), m_deadzone_z(0), m_deadzone_r(0)
{
}

// Dromed.exe 0x0063F3F0
void cIBJoyAxisProcess::ProcessXY(double *x, double *y)
{
    ApplyDeadzone(x, y, m_deadzone_x);
    ApplyDeadzone(y, x, m_deadzone_y);
}

// Dromed.exe 0x0063F420
void cIBJoyAxisProcess::ProcessZR(double *z, double *r)
{
    ApplyDeadzone(z, r, m_deadzone_z);
    ApplyDeadzone(r, z, m_deadzone_r);
}

// Dromed.exe 0x0063F450: inside the dead zone 0, outside it scaled to
// reach 1 at the end.
void cIBJoyAxisProcess::ApplyDeadzone(double *x, double *, double deadzone)
{
    double mag = *x < 0 ? -*x : *x;

    if (mag < deadzone) {
        *x = 0;
        return;
    }
    mag = (mag - deadzone) * (1.0 / (1.0 - deadzone));
    *x = *x < 0.0 ? -mag : mag;
}
