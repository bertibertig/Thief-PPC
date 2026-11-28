// Thief PPC: src\framewrk\gen_bind.cpp (Dromed.exe module gen_bind.obj),
// the input binder's variables of the player's moves and their procs:
// a key bound to "+walk" sets "forward" to 1 while it is down, the proc
// then sets the player's speed (plyrmode.cpp); the mouse's axes go to
// "mturn"/"mlook" and turn the head (headmove.c). InitIBVars registers
// them, the game's own (drk_bind.cpp) and the .bnd files; a command
// bound to something that is no variable runs as a command (GenericBind).
//
// The player is never in water, climbing or mantling in the port yet; the
// head's rotational velocity (look up/down keys) is a stand-in
// (UnportedInput.cpp). No cheats: "fly" does nothing.

#include <stdlib.h>
#include <string.h>

#include "cfgtool.h"
#include "command.h"
#include "config.h"
#include "event.h"
#include "gen_bind.h"
#include "headmove.h"
#include "kb.h"
#include "phmod.h"
#include "phmodata.h"

IInputBinder *g_pInputBinder;

// Dromed.exe 0x007B3E7C
static void (*gInitGameIBVars)(void);
// Dromed.exe 0x007B3E84, 0x007B3E88: the handler's region and id.
static Region *g_root;
static int g_cookie;
// Dromed.exe 0x007B3E74, 0x006A3420: joystick_enable and
// joystick_sensitivity.
static int g_joystickActive;
static float g_joystickSensitivity = 1.0f;
// Dromed.exe 0x007B3E78: the freelook key is held.
static int g_freelookOn;

// The physics' state of the player (GetStates). Dromed.exe 0x007B3E80
// is g_on_ground.
static int g_on_ground, g_in_water, g_climbing, g_mantling;

// A user variable's value ("echo $name"; the binder lowercases the
// command in place, 1.37's strings are writable data).
static float EchoVar(const char *echo)
{
    char cmd[64];

    strncpy(cmd, echo, sizeof(cmd) - 1);
    cmd[sizeof(cmd) - 1] = '\0';
    return (float)atof(g_pInputBinder->ProcessCmd(cmd));
}

static float Clamp2(float val)
{
    return val > 2.0f ? 2.0f : val < -2.0f ? -2.0f : val;
}

// Dromed.exe 0x004179C0
static char *ForwardProc(char *, char *val, int)
{
    if (GetPlayerMode() != kPM_Dead) {
        SetForwardState((float)atof(val));
        UpdatePlayerSpeed();
    }
    return NULL;
}

// Dromed.exe 0x004179F0
static char *JoyForwardProc(char *, char *val, int)
{
    if (GetPlayerMode() != kPM_Dead && g_joystickActive) {
        SetForwardState(Clamp2(g_joystickSensitivity * -2.0f * (float)atof(val)));
        UpdatePlayerSpeed();
    }
    return NULL;
}

// Dromed.exe 0x00417A70
static char *TurnProc(char *, char *val, int)
{
    if (GetPlayerMode() != kPM_Dead) {
        SetTurningState((float)atof(val));
        UpdatePlayerSpeed();
    }
    return NULL;
}

// Dromed.exe 0x00417AA0
static char *JoyTurnProc(char *, char *val, int)
{
    if (GetPlayerMode() != kPM_Dead && g_joystickActive) {
        SetTurningState(Clamp2((g_joystickSensitivity + g_joystickSensitivity) * (float)atof(val)));
        UpdatePlayerSpeed();
    }
    return NULL;
}

// Dromed.exe 0x00417B20
static char *SidestepProc(char *, char *val, int)
{
    if (GetPlayerMode() != kPM_Dead) {
        SetSidestepState((float)atof(val));
        UpdatePlayerSpeed();
    }
    return NULL;
}

// Dromed.exe 0x00417B50
static char *JoySidestepProc(char *, char *val, int)
{
    if (GetPlayerMode() != kPM_Dead && g_joystickActive) {
        SetSidestepState(Clamp2((g_joystickSensitivity + g_joystickSensitivity) * (float)atof(val)));
        UpdatePlayerSpeed();
    }
    return NULL;
}

// Dromed.exe 0x00417BD0: the stick's x axis turns with joy_rotate, else
// steps sideways.
static char *JoyXAxisProc(char *name, char *val, int down)
{
    if (EchoVar("echo $joy_rotate") == 0.0f)
        JoySidestepProc(name, val, down);
    else
        JoyTurnProc(name, val, down);
    return NULL;
}

// Dromed.exe 0x00417C30: up and down without gravity, with cheats only
// (not reconstructed).
static char *FlyProc(char *, char *, int)
{
    return NULL;
}

// Dromed.exe 0x00417D20
static char *MouseTurnProc(char *, char *val, int)
{
    if (GetPlayerMode() != kPM_Dead)
        headmoveSetRelPosX((float)atof(val) * EchoVar("echo $mouse_sensitivity"));
    return NULL;
}

// Dromed.exe 0x00417D70: up and down only with freelook (or, without it,
// while the freelook key is held); mouse_invert swaps it.
static char *MouseLookProc(char *, char *val, int)
{
    float move, sens;

    if (GetPlayerMode() == kPM_Dead)
        return NULL;
    move = (float)atof(val);
    sens = EchoVar("echo $mouse_sensitivity");
    if ((EchoVar("echo $freelook") != 0.0f) != g_freelookOn) {
        if (EchoVar("echo $mouse_invert") == 0.0f)
            headmoveSetRelPosY(-(move * sens));
        else
            headmoveSetRelPosY(move * sens);
    }
    return NULL;
}

// Dromed.exe 0x00417E40: the head pitches at 90 degrees a second times
// the value (the camera's zoom is always 1 in the port).
static char *ZLookProc(char *, char *val, int)
{
    float look;

    if (GetPlayerMode() == kPM_Dead)
        return NULL;
    look = (float)atof(val);
    if (look == 0.0f) {
        PhysStopControlRotationalVelocity();
        return NULL;
    }
    PhysAxisControlSubModRotationalVelocity(0, 1, -(GetRotSpeedScale() * 1.57f * look));
    headmoveTouch();
    return NULL;
}

// Dromed.exe 0x00417EC0, 0x00417F50 (LookUpProc, LookDownProc)
static void LookUpDown(char *val, float rate)
{
    if (GetPlayerMode() == kPM_Dead)
        return;
    if (atof(val) == 1.0) {
        PhysAxisControlSubModRotationalVelocity(0, 1, GetRotSpeedScale() * rate);
        headmoveTouch();
    } else
        PhysStopControlRotationalVelocity();
}

static char *LookUpProc(char *, char *val, int)
{
    LookUpDown(val, -1.57f);
    return NULL;
}

static char *LookDownProc(char *, char *val, int)
{
    LookUpDown(val, 1.57f);
    return NULL;
}

// Dromed.exe 0x00417FD0
static char *LookCenterProc(char *, char *, int)
{
    if (GetPlayerMode() != kPM_Dead) {
        PhysZeroRotationalVelocity();
        headmoveReset(FALSE);
    }
    return NULL;
}

// Dromed.exe 0x00418020, 0x004180A0 (TiltLeftProc, TiltRightProc)
static void Tilt(char *val, float rate)
{
    if (GetPlayerMode() == kPM_Dead)
        return;
    if (atof(val) == 1.0) {
        PhysAxisControlSubModRotationalVelocity(0, 0, GetRotSpeedScale() * rate);
        headmoveTouch();
    } else
        PhysStopControlRotationalVelocity();
}

static char *TiltLeftProc(char *, char *val, int)
{
    Tilt(val, -3.14f);
    return NULL;
}

static char *TiltRightProc(char *, char *val, int)
{
    Tilt(val, 3.14f);
    return NULL;
}

// Dromed.exe 0x004181D0
static void GetStates(void)
{
    g_on_ground = g_pPlayerModel != NULL && PhysObjOnGround(g_pPlayerModel);
    g_in_water = FALSE;
    g_climbing = PhysPlayerIsClimbing();
    g_mantling = PhysPlayerIsMantling();
}

// Dromed.exe 0x00418120, 0x00418220, 0x004182D0 (LeanLeftProc,
// LeanRightProc, LeanForwardProc): standing or crouched on dry ground the
// head leans out; letting go returns to the mode's rest motion.
static void Lean(char *val, int standMotion, int crouchMotion)
{
    if (GetPlayerMode() == kPM_Dead)
        return;
    GetStates();
    if (atof(val) == 1.0) {
        if (!g_on_ground || g_in_water)
            return;
        if (GetPlayerMode() == kPM_Stand)
            PlayerMotionActivate(standMotion);
        else if (GetPlayerMode() == kPM_Crouch)
            PlayerMotionActivate(crouchMotion);
        if (GetPlayerMode() == kPM_Stand || GetPlayerMode() == kPM_Crouch)
            SetLeaningState(TRUE);
        return;
    }
    if (GetPlayerMode() == kPM_Stand || GetPlayerMode() == kPM_Crouch)
        PlayerMotionActivate(PlayerMotionGetRest());
    SetLeaningState(FALSE);
}

static char *LeanLeftProc(char *, char *val, int)
{
    Lean(val, kMoLeanLeft, kMoCrouchLeanLeft);
    return NULL;
}

static char *LeanRightProc(char *, char *val, int)
{
    Lean(val, kMoLeanRight, kMoCrouchLeanRight);
    return NULL;
}

static char *LeanForwardProc(char *, char *val, int)
{
    Lean(val, kMoLeanForward, kMoCrouchLeanForward);
    return NULL;
}

// Dromed.exe 0x00418380 (JumpProc): RAW_JUMP_SPEED 14.
static char *JumpProc(char *, char *val, int)
{
    if (GetPlayerMode() == kPM_Dead)
        return NULL;
    GetStates();
    if (atof(val) == 1.0) {
        SetJumpState(TRUE);
        if ((g_on_ground || g_in_water || g_climbing) && !g_mantling)
            PhysPlayerJump(14.0f);
    } else {
        // Letting go of jump stops a mantle.
        SetJumpState(FALSE);
        if (g_mantling && g_pPlayerModel != NULL)
            BreakMantle(g_pPlayerModel);
    }
    return NULL;
}

// Dromed.exe 0x00418420 (CrouchProc): a toggle on the ground.
static char *CrouchProc(char *, char *, int)
{
    if (GetPlayerMode() == kPM_Dead)
        return NULL;
    GetStates();
    if (!g_on_ground)
        return NULL;
    if (GetPlayerMode() == kPM_Stand)
        SetPlayerMode(kPM_Crouch);
    else if (GetPlayerMode() == kPM_Crouch)
        SetPlayerMode(kPM_Stand);
    return NULL;
}

// Dromed.exe 0x00418480 (CrouchHoldProc): crouched while held.
static char *CrouchHoldProc(char *, char *val, int)
{
    if (GetPlayerMode() == kPM_Dead)
        return NULL;
    GetStates();
    if (atof(val) == 1.0) {
        if (g_on_ground && GetPlayerMode() == kPM_Stand)
            SetPlayerMode(kPM_Crouch);
    } else if (g_on_ground && GetPlayerMode() == kPM_Crouch)
        SetPlayerMode(kPM_Stand);
    return NULL;
}

// Dromed.exe 0x004184F0: letting go with lookspring levels the view.
static char *FreelookOnProc(char *name, char *val, int down)
{
    if (GetPlayerMode() == kPM_Dead)
        return NULL;
    if (atof(val) == 0.0) {
        g_freelookOn = FALSE;
        if (EchoVar("echo $lookspring") != 0.0f) {
            LookCenterProc(name, val, down);
            headmoveSetRelPosY(0);
        }
    } else
        g_freelookOn = TRUE;
    return NULL;
}

// Dromed.exe 0x00418570
static char *CreepOnProc(char *, char *val, int)
{
    if (GetPlayerMode() != kPM_Dead) {
        SetCreepState(atof(val) == 1.0);
        UpdatePlayerSpeed();
    }
    return NULL;
}

// Dromed.exe 0x004185C0
static char *SlideOnProc(char *, char *val, int)
{
    if (GetPlayerMode() != kPM_Dead) {
        SetForceSidestepState(atof(val) == 1.0);
        UpdatePlayerSpeed();
    }
    return NULL;
}

// Dromed.exe 0x00418610: the user variables (options) only hold values.
static char *NoProc(char *, char *, int)
{
    return NULL;
}

#define VAR(name, proc, agg) { name, "0", 0, proc, agg, "" }
#define ALIAS(name, cmd) { name, cmd, IBFLAG_ALIAS, NULL, NULL, "" }
#define ALIASES(name, var, val)                                                                       \
    ALIAS("+" name, "+" var " " val), ALIAS("-" name, "-" var " " val), ALIAS(name, var " toggle " val)

// Dromed.exe 0x006A3428 (g_gen_ib_vars)
static IB_var g_gen_ib_vars[] = {
    VAR("forward", ForwardProc, IBAddActiveAgg),
    VAR("turn", TurnProc, IBAddActiveAgg),
    VAR("sidestep", SidestepProc, IBAddActiveAgg),
    VAR("fly", FlyProc, IBAddActiveAgg),
    VAR("zlook", ZLookProc, IBAddActiveAgg),
    VAR("joyforward", JoyForwardProc, IBAddActiveAgg),
    VAR("joyxaxis", JoyXAxisProc, IBAddActiveAgg),
    VAR("joysidestep", JoySidestepProc, IBAddActiveAgg),
    VAR("joyturn", JoyTurnProc, IBAddActiveAgg),
    VAR("mturn", MouseTurnProc, NULL),
    VAR("mlook", MouseLookProc, NULL),
    VAR("lookup", LookUpProc, NULL),
    VAR("lookdown", LookDownProc, NULL),
    VAR("lookcenter", LookCenterProc, NULL),
    VAR("tiltleft", TiltLeftProc, NULL),
    VAR("tiltright", TiltRightProc, NULL),
    VAR("leanleft", LeanLeftProc, NULL),
    VAR("leanright", LeanRightProc, NULL),
    VAR("leanforward", LeanForwardProc, NULL),
    VAR("jump", JumpProc, NULL),
    VAR("crouch", CrouchProc, NULL),
    VAR("crouchhold", CrouchHoldProc, NULL),
    VAR("freelookon", FreelookOnProc, NULL),
    VAR("creepon", CreepOnProc, NULL),
    VAR("slideon", SlideOnProc, NULL),
    ALIASES("walk", "forward", "1"),
    ALIASES("walkfast", "forward", "2"),
    ALIASES("back", "forward", "-1"),
    ALIASES("backfast", "forward", "-2"),
    ALIAS("+look_up", "+zlook 1"),
    ALIAS("-look_up", "-zlook 1"),
    ALIAS("+look_down", "+zlook -1"),
    ALIAS("-look_down", "-zlook -1"),
    ALIASES("moveleft", "sidestep", "-1"),
    ALIASES("moveleftfast", "sidestep", "-2"),
    ALIASES("moveright", "sidestep", "1"),
    ALIASES("moverightfast", "sidestep", "2"),
    ALIASES("turnleft", "turn", "-1"),
    ALIASES("turnleftfast", "turn", "-2"),
    ALIASES("turnright", "turn", "1"),
    ALIASES("turnrightfast", "turn", "2"),
    { "bow_zoom", "0", 0, NoProc, NULL, "" },
    { "mouse_invert", "0", 0, NoProc, NULL, "" },
    { "lookspring", "0", 0, NoProc, NULL, "" },
    { "freelook", "1", 0, NoProc, NULL, "" },
    { "mouse_sensitivity", "1", 0, NoProc, NULL, "" },
    { "joy_rotate", "0", 0, NoProc, NULL, "" },
    { "", "", 0, NULL, NULL, "" },
};

// Dromed.exe 0x00417920: the binder's handler on the screen's root
// region for events, then context (poll: the held keys' commands again).
void InstallIBHandler(ulong context, ulong events, int poll)
{
    tBindHandler handler;
    uiSlab *slab;

    g_pInputBinder->GetHandler(&handler);
    uiGetCurrentSlab(&slab);
    g_root = slab->creg;
    uiInstallRegionHandler(g_root, events, handler, NULL, &g_cookie);
    g_pInputBinder->SetContext(context, poll);
    g_pInputBinder->PollAllKeys();
}

// Dromed.exe 0x00417990
void RemoveIBHandler(void)
{
    uiRemoveRegionHandler(g_root, g_cookie);
}

// Dromed.exe 0x004179B0
void SetGameIBVarsFunc(void (*func)(void))
{
    gInitGameIBVars = func;
}

// Dromed.exe 0x00418620: the commands that are no variable.
static char *GenericBind(char *cmd, char *, int)
{
    CommandExecute(cmd);
    return NULL;
}

// Dromed.exe 0x00418830: the keyboard of the system's language: German
// 2, Spanish 6, French 1, Italian 5, else US. Port: the language of the
// build.
static uchar DefaultKbCountry(void)
{
#if THIEF_LANGUAGE_GERMAN
    return KBC_GR;
#else
    return KBC_US;
#endif
}

// Dromed.exe 0x004187F0: kb_country overrides it.
static void SetKbCountry(void)
{
    int country = DefaultKbCountry();

    config_get_int("kb_country", &country);
    kb_set_country((uchar)country);
}

// Dromed.exe 0x00418630: the variables, the game's, the bindings of
// context 1 (game): default.bnd (all, "game", "all" lines), the game's
// ("dark.bnd") and user.bnd. DromEd also makes context 2 (the editor's)
// with the "edit" lines of default.bnd and ends in it; the game build
// does not (EDITOR only): the editor's "w+shift" would take Shift+W from
// the creeping walk (the keys held are shared by all contexts).
void InitIBVars(void)
{
    char game[128], gameBnd[256], defaultBnd[256];
    char *space;

    g_pInputBinder->VarSet(g_gen_ib_vars);
    if (gInitGameIBVars != NULL)
        gInitGameIBVars();
    game[0] = '\0';
    config_get_raw("game", game, sizeof(game));
    for (space = game; *space != ' ' && *space != '\0'; ++space)
        ;
    *space = '\0';
    strcat(game, ".bnd");
    if (!find_file_in_config_path(gameBnd, game, "include_path"))
        strcpy(gameBnd, game);
    if (!find_file_in_config_path(defaultBnd, "default.bnd", "include_path"))
        strcpy(defaultBnd, "default.bnd");
    if (config_get_raw("joystick_enable", NULL, 0))
        g_joystickActive = TRUE;
    config_get_float("joystick_sensitivity", &g_joystickSensitivity);
    g_pInputBinder->SetContext(1, TRUE);
    g_pInputBinder->LoadBndFile(defaultBnd, 1, NULL);
    g_pInputBinder->LoadBndFile(defaultBnd, 1, (char *)"game");
    g_pInputBinder->LoadBndFile(defaultBnd, (ulong)-1, (char *)"all");
    g_pInputBinder->LoadBndFile(gameBnd, 1, NULL);
    g_pInputBinder->LoadBndFile((char *)"user.bnd", 1, NULL);
    g_pInputBinder->SetContext(0x10, TRUE);
    g_pInputBinder->SetMasterProcessCallback(GenericBind);
    SetKbCountry();
}
