// Thief PPC: src\sim\plyrmode.cpp (Dromed.exe module plyrmode.obj), the
// player's mode (standing, crouching, jumping ...) and the movement keys'
// speeds. The modes' motions (camera bob, landing) and the speed scale
// list (power-ups, carried bodies) are not here yet: the stand mode's
// base speed scale is 1.

#include "phmod.h"
#include "headmove.h"
#include "phmodata.h"

// g_ModeBaseSpeeds (0x006ACE18), per mode the translation and the
// rotation scale: stand, crouch, swim, climb, body carry, slide, jump,
// dead.
static const struct {
    float trans, rot;
} kModeBaseSpeeds[] = { { 1.0f, 1.0f }, { 0.6f, 0.6f }, { 0.7f, 0.7f }, { 0.5f, 0.7f },
                        { 1.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f }, { 0.0f, 0.0f } };

// g_ModeMotions (0x006ACDB8): each mode's rest motion and its strides
// (indexed by "left": TRUE takes the second).
static const struct {
    int atRest, stride[2];
} kModeMotions[] = {
    { kMoNormal, { kMoStrideLeft, kMoStrideRight } },  { kMoCrouch, { kMoCrawlLeft, kMoCrawlRight } },
    { kMoNormal, { kMoNormal, kMoNormal } },           { kMoNormal, { kMoNormal, kMoNormal } },
    { kMoWithBody, { kMoWithBodyLeft, kMoWithBodyRight } }, { kMoNormal, { kMoNormal, kMoNormal } },
    { kMoNormal, { kMoNormal, kMoNormal } },           { kMoNormal, { kMoNormal, kMoNormal } },
};

static ePlayerMode s_curMode = kPM_Stand;
static int s_leaning, s_jumping;
static int s_creepOn, s_forceSidestep;
static float s_forward, s_sidestep, s_turning;

ePlayerMode GetPlayerMode(void)
{
    return s_curMode;
}

// Dromed.exe 0x00439AE0 (cPlayerMode::SetMode; death is not here yet)
void SetPlayerMode(ePlayerMode mode)
{
    int changed = s_curMode != mode;

    PlayerMotionSetRest(kModeMotions[mode].atRest);
    PlayerModeActivateRestMotion();
    s_curMode = mode;
    if (changed)
        UpdatePlayerSpeed();
}

// Dromed.exe 0x0043AB50 (cPlayerMode::SetJumpState)
void SetJumpState(int jumping)
{
    s_jumping = jumping;
}

// Dromed.exe 0x0043AB60
int IsJumping(void)
{
    return s_jumping;
}

// Dromed.exe 0x0043AB80
int IsLeaning(void)
{
    return s_leaning;
}

// Dromed.exe 0x0043AB70
void SetLeaningState(int leaning)
{
    s_leaning = leaning;
}

// Dromed.exe 0x00439C30 (cPlayerMode::ActivateStrideMotion; the rope's
// swing when climbing is not here yet)
void PlayerModeActivateStrideMotion(int left)
{
    if (!IsLeaning())
        PlayerMotionActivate(kModeMotions[s_curMode].stride[left ? 1 : 0]);
}

// Dromed.exe 0x00439D30
void PlayerModeActivateLandingMotion(void)
{
    if (s_curMode == kPM_Stand || s_curMode == kPM_Jump)
        PlayerMotionActivate(kMoJumpLand);
}

// Dromed.exe 0x00439D50
void PlayerModeActivateRestMotion(void)
{
    if (!IsLeaning())
        PlayerMotionActivate(PlayerMotionGetRest());
}

// A new player: standing, at rest.
void PlayerModeReset(void)
{
    s_curMode = kPM_Stand;
    s_leaning = s_jumping = FALSE;
    PlayerMotionSetRest(kMoNormal);
}

// Dromed.exe 0x0043AA70 (cPlayerMode::GetTransSpeedScale)
float GetTransSpeedScale(void)
{
    return kModeBaseSpeeds[s_curMode].trans;
}

// Dromed.exe 0x0043AAE0 (cPlayerMode::GetRotSpeedScale)
float GetRotSpeedScale(void)
{
    return kModeBaseSpeeds[s_curMode].rot;
}

// Dromed.exe 0x0043ABA0: the "forward" command's value, -2..2 (+walkfast
// is "forward 2").
void SetForwardState(float forward)
{
    if (forward > 2.0f)
        forward = 2.0f;
    else if (forward < -2.0f)
        forward = -2.0f;
    s_forward = forward;
}

void SetSidestepState(float sidestep)
{
    if (sidestep > 2.0f)
        sidestep = 2.0f;
    else if (sidestep < -2.0f)
        sidestep = -2.0f;
    s_sidestep = sidestep;
}

// Dromed.exe 0x0043AC20 (cPlayerMode::SetTurningState): the "turn"
// command's value, -2..2 (+turnleftfast is "turn -2").
void SetTurningState(float turning)
{
    if (turning > 2.0f)
        turning = 2.0f;
    else if (turning < -2.0f)
        turning = -2.0f;
    s_turning = turning;
}

void SetCreepState(int creep)
{
    s_creepOn = creep;
}

// Dromed.exe 0x0043AB90 (cPlayerMode::SetForceSidestepState): "slideon": the turn keys
// step sideways while it is held.
void SetForceSidestepState(int slide)
{
    s_forceSidestep = slide;
}

// Dromed.exe 0x0043A550 (cPlayerMode::UpdatePlayerSpeed): forward
// 5.5 per unit (creeping 2.75), back 2.75 (1.375), sideways 3.85 (1.925),
// to the right for positive values; times the mode's speed scale. With
// slideon held the turn keys step sideways instead. Turning is the
// head's, as with the mouse (KEYBOARD_TURNING_SIMULATES_MOUSELOOK).
void UpdatePlayerSpeed(void)
{
    float scale = GetTransSpeedScale(), side;

    if (g_pPlayerModel == NULL)
        return;
    if (s_forward == 0.0f)
        PhysStopAxisControlVelocity(0);
    else if (s_forward > 0.0f)
        PhysAxisControlVelocity(0, scale * s_forward * (s_creepOn ? 2.75f : 5.5f));
    else
        PhysAxisControlVelocity(0, scale * -s_forward * (s_creepOn ? -1.375f : -2.75f));
    if (s_sidestep == 0.0f && (!s_forceSidestep || s_turning == 0.0f))
        PhysStopAxisControlVelocity(1);
    else {
        side = s_sidestep != 0.0f ? s_sidestep : s_turning;
        PhysAxisControlVelocity(1, -side * scale * (s_creepOn ? 1.925f : 3.85f));
    }
    headmoveSetKeyboardInput(s_turning != 0.0f && !s_forceSidestep ? s_turning : 0.0f);
}
