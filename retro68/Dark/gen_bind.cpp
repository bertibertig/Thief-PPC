// Thief PPC: src\framewrk\gen_bind.cpp (Dromed.exe module gen_bind.obj),
// the input binding variables of the player's moves: jump, crouch and
// leaning (static procs, reached through the IB variables "jump",
// "crouch", "leanleft", "leanright", "leanforward"). The value is the
// bound command's: 1 when a "+" key goes down, 0 when it comes up. The
// player is never in water, climbing or mantling in the port yet.

#include "phmod.h"
#include "phmodata.h"

// The physics' state of the player (GetStates).
static int g_on_ground, g_in_water, g_climbing, g_mantling;

// Dromed.exe 0x004181D0
static void GetStates(void)
{
    g_on_ground = g_pPlayerModel != NULL && PhysObjOnGround(g_pPlayerModel);
    g_in_water = FALSE;
    g_climbing = FALSE;
    g_mantling = FALSE;
}

// Dromed.exe 0x00418380 (JumpProc): RAW_JUMP_SPEED 14.
void BindJump(float val)
{
    if (GetPlayerMode() == kPM_Dead)
        return;
    GetStates();
    if (val == 1.0f) {
        SetJumpState(TRUE);
        if ((g_on_ground || g_in_water || g_climbing) && !g_mantling)
            PhysPlayerJump(14.0f);
    } else
        SetJumpState(FALSE);
}

// Dromed.exe 0x00418420 (CrouchProc): crouch is a toggle on the ground.
void BindCrouch(float val)
{
    (void)val;
    if (GetPlayerMode() == kPM_Dead)
        return;
    GetStates();
    if (!g_on_ground)
        return;
    if (GetPlayerMode() == kPM_Stand)
        SetPlayerMode(kPM_Crouch);
    else if (GetPlayerMode() == kPM_Crouch)
        SetPlayerMode(kPM_Stand);
}

// Dromed.exe 0x00418120, 0x00418220, 0x004182D0 (LeanLeftProc,
// LeanRightProc, LeanForwardProc): standing or crouched on dry ground the
// head leans out; letting go returns to the mode's rest motion.
static void Lean(float val, int standMotion, int crouchMotion)
{
    if (GetPlayerMode() == kPM_Dead)
        return;
    GetStates();
    if (val == 1.0f) {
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

void BindLeanLeft(float val)
{
    Lean(val, kMoLeanLeft, kMoCrouchLeanLeft);
}

void BindLeanRight(float val)
{
    Lean(val, kMoLeanRight, kMoCrouchLeanRight);
}

void BindLeanForward(float val)
{
    Lean(val, kMoLeanForward, kMoCrouchLeanForward);
}
