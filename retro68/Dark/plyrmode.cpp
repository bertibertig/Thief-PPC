// Thief PPC: src\sim\plyrmode.cpp (Dromed.exe module plyrmode.obj), the
// player's mode (standing, crouching, jumping ...) and the movement keys'
// speeds. The modes' motions (camera bob, landing) and the speed scale
// list (power-ups, carried bodies) are not here yet: the stand mode's
// base speed scale is 1.

#include "phmod.h"
#include "headmove.h"

// g_ModeBaseSpeeds, the translation half: stand, crouch, swim, climb,
// body carry, slide, jump, dead.
static const float kModeBaseSpeeds[] = { 1.0f, 0.6f, 0.7f, 0.5f, 1.0f, 1.0f, 1.0f, 0.0f };

static ePlayerMode s_curMode = kPM_Stand;
static int s_creepOn;
static float s_forward, s_sidestep, s_turning;

ePlayerMode GetPlayerMode(void)
{
    return s_curMode;
}

// cPlayerMode::SetMode (without the rest motions)
void SetPlayerMode(ePlayerMode mode)
{
    int changed = s_curMode != mode;

    s_curMode = mode;
    if (changed)
        UpdatePlayerSpeed();
}

// Dromed.exe 0x0043AA70 (cPlayerMode::GetTransSpeedScale)
float GetTransSpeedScale(void)
{
    return kModeBaseSpeeds[s_curMode];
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

// Dromed.exe 0x0043A550 (cPlayerMode::UpdatePlayerSpeed): forward
// 5.5 per unit (creeping 2.75), back 2.75 (1.375), sideways 3.85 (1.925),
// to the right for positive values; times the mode's speed scale. Turning
// is the head's, as with the mouse (KEYBOARD_TURNING_SIMULATES_MOUSELOOK).
void UpdatePlayerSpeed(void)
{
    float scale = GetTransSpeedScale();

    if (g_pPlayerModel == NULL)
        return;
    if (s_forward == 0.0f)
        PhysStopAxisControlVelocity(0);
    else if (s_forward > 0.0f)
        PhysAxisControlVelocity(0, scale * s_forward * (s_creepOn ? 2.75f : 5.5f));
    else
        PhysAxisControlVelocity(0, scale * -s_forward * (s_creepOn ? -1.375f : -2.75f));
    if (s_sidestep == 0.0f)
        PhysStopAxisControlVelocity(1);
    else
        PhysAxisControlVelocity(1, scale * -s_sidestep * (s_creepOn ? 1.925f : 3.85f));
    headmoveSetKeyboardInput(s_turning);
}
