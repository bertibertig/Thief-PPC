// Thief PPC: src\sim\plyrmov.cpp (Dromed.exe module plyrmov.obj), the
// player's footsteps: every 2.5 to 4 units of foot travel a stride motion
// (the head bob) on alternating feet, the rest motion when stopping, the
// landing motion after a fall. The original keeps the ground object (the
// texture's archetype) and plays the footstep and landing sounds; the
// port only knows whether the player stands on something, and has no
// sounds here yet.

#include "phmod.h"
#include "simtime.h"

#include <math.h>

// cPlayerMovement's config (constructor 0x0043AF50): landing_min_ms,
// landing_cutoff_vel.
static const ulong kLandingMinMs = 200;
static const int kLandingCutoffVel = 2;

static int s_onGround;
static mxs_vector s_lastFootLoc;
static long s_lastFootTime = -1;
static int s_rightFootNext;

void PlayerMovementReset(void)
{
    s_onGround = FALSE;
    s_lastFootLoc.x = s_lastFootLoc.y = s_lastFootLoc.z = 0;
    s_lastFootTime = -1;
    s_rightFootNext = FALSE;
}

// Dromed.exe 0x0043B030
void PlayerMovementLeaveGround(void)
{
    if (g_pPlayerModel == NULL)
        return;
    s_onGround = FALSE;
    s_lastFootLoc = g_pPlayerModel->sub[PLAYER_FOOT].pos.loc.vec;
    s_lastFootTime = (long)GetSimTime();
}

// Dromed.exe 0x0043B060: falling faster than 2, the head dips (the
// landing sound is not here yet).
void PlayerMovementLandOnGround(void)
{
    if (g_pPlayerModel == NULL)
        return;
    s_onGround = TRUE;
    if (GetSimTime() - (ulong)s_lastFootTime > kLandingMinMs && g_pPlayerModel->velocity.z < -kLandingCutoffVel)
        PlayerModeActivateLandingMotion();
}

void PlayerMovementSetGroundObj(int onGround)
{
    s_onGround = onGround;
}

// cPlayerMovement::SetLastFoot (CheckClimb sets the members directly):
// the foot's last step there and then.
void PlayerMovementSetLastFoot(const mxs_vector &foot, long time)
{
    s_lastFootLoc = foot;
    s_lastFootTime = time;
}

int PlayerMovementOnGround(void)
{
    return s_onGround;
}

// Dromed.exe 0x0043B130 (cPlayerMovement::Update; the stride sounds are
// not here yet). Moving terrain under the player is not in the port.
void PlayerMovementUpdate(void)
{
    const sPhysModel *model = g_pPlayerModel;
    mxs_vector foot, d;
    float speed, footstepDist, dist2;

    if (model == NULL)
        return;
    speed = sqrtf(model->velocity.x * model->velocity.x + model->velocity.y * model->velocity.y +
                  model->velocity.z * model->velocity.z);
    if (speed < 5.0f)
        footstepDist = 2.5f;
    else if (speed > 15.0f)
        footstepDist = 4.0f;
    else
        footstepDist = 2.5f + 3.0f * ((speed - 5.0f) / 10.0f);
    foot = model->sub[PLAYER_FOOT].pos.loc.vec;
    d.x = s_lastFootLoc.x - foot.x;
    d.y = s_lastFootLoc.y - foot.y;
    d.z = s_lastFootLoc.z - foot.z;
    dist2 = d.x * d.x + d.y * d.y + d.z * d.z;
    if (speed > 1.0f && (s_lastFootTime < 0 || dist2 > footstepDist * footstepDist)) {
        int onGround = PhysObjOnGround(model);
        ePlayerMode mode = GetPlayerMode();

        if (mode != kPM_Jump && (mode != kPM_Stand || onGround)) {
            s_lastFootLoc = foot;
            s_lastFootTime = (long)GetSimTime();
        }
        if (speed > 1.5f) {
            int doStride = TRUE;

            // Standing, crouching or carrying, the head bobs on the ground
            // only.
            if ((mode == kPM_Stand || mode == kPM_Crouch || mode == kPM_BodyCarry) && !onGround)
                doStride = FALSE;
            if (doStride) {
                PlayerModeActivateStrideMotion(!s_rightFootNext);
                s_rightFootNext = !s_rightFootNext;
            }
        }
    }
    // Coming to a stop.
    if (GetSimTime() - (ulong)s_lastFootTime > 100 && speed > 0.1f &&
        (dist2 > (footstepDist * 0.5f) * (footstepDist * 0.5f) || speed < 1.5f))
        PlayerModeActivateRestMotion();
    if (speed < 1.0f)
        s_lastFootTime = -1;
}
