// Thief PPC: src\physics\phmotion.cpp (Dromed.exe module phmotion.obj),
// cPlayerMotion: the active player motion blends the head, foot and body
// submodels' offsets towards its targets; a held motion (a stride, the
// landing) falls back to the rest motion of the player's mode. The motion
// list (ActivateList, for mantling) is not here yet.

#include "phmod.h"
#include "phmodata.h"

static int s_activeMotion = kMoNormal, s_restMotion = kMoNormal;
static float s_timeDuration, s_timeHoldLength, s_timeActive;
static mxs_vector s_targOffset[PLAYER_MOTION_SUBMODELS], s_curOffset[PLAYER_MOTION_SUBMODELS];

// Dromed.exe 0x00530130 (cPlayerMotion::Activate)
void PlayerMotionActivate(int motion)
{
    const sPlayerMotionData *data;
    int i;

    if ((s_activeMotion == kMoDisable && motion != kMoEnable) || motion == s_activeMotion)
        return;
    s_activeMotion = motion;
    for (i = 0; i < PLAYER_MOTION_SUBMODELS; ++i)
        s_targOffset[i].x = s_targOffset[i].y = s_targOffset[i].z = 0;
    if (motion >= kMoDisable || motion < kMoNormal)
        return;
    data = &PlayerMotionTable[motion];
    s_timeDuration = data->duration;
    s_timeHoldLength = data->holdLen;
    s_timeActive = 0;
    for (i = 0; i < data->numOffsets; ++i) {
        mxs_vector *targ = &s_targOffset[data->offset[i].submod];

        targ->x = data->offset[i].vec[0];
        targ->y = data->offset[i].vec[1];
        targ->z = data->offset[i].vec[2];
    }
}

int PlayerMotionGetActive(void)
{
    return s_activeMotion;
}

void PlayerMotionSetRest(int motion)
{
    s_restMotion = motion;
}

int PlayerMotionGetRest(void)
{
    return s_restMotion;
}

// Dromed.exe 0x005302C0 (cPlayerMotion::GetOffset): the knee and shin
// have none.
void PlayerMotionGetOffset(int subModId, mxs_vector *offset)
{
    if (subModId < PLAYER_MOTION_SUBMODELS)
        *offset = s_curOffset[subModId];
    else
        offset->x = offset->y = offset->z = 0;
}

// Dromed.exe 0x00530330 (cPlayerMotion::Update): dt in milliseconds of
// sim time.
void PlayerMotionUpdate(float dt)
{
    int i;

    s_timeActive += dt * 0.001f;
    for (i = 0; i < PLAYER_MOTION_SUBMODELS; ++i) {
        if (s_timeDuration > 0.0f && s_timeActive < s_timeDuration) {
            float t = s_timeActive / s_timeDuration;

            s_curOffset[i].x += (s_targOffset[i].x - s_curOffset[i].x) * t;
            s_curOffset[i].y += (s_targOffset[i].y - s_curOffset[i].y) * t;
            s_curOffset[i].z += (s_targOffset[i].z - s_curOffset[i].z) * t;
        } else
            s_curOffset[i] = s_targOffset[i];
    }
    if (s_timeHoldLength > 0.0f && s_timeActive > s_timeDuration + s_timeHoldLength)
        PlayerMotionActivate(s_restMotion);
}

// ResetPlayerMotion (phmoapi.cpp): a new cPlayerMotion, normal at rest.
void PlayerMotionReset(void)
{
    int i;

    s_activeMotion = kMoInvalid;
    s_restMotion = kMoNormal;
    for (i = 0; i < PLAYER_MOTION_SUBMODELS; ++i)
        s_curOffset[i].x = s_curOffset[i].y = s_curOffset[i].z = 0;
    PlayerMotionActivate(kMoNormal);
}
