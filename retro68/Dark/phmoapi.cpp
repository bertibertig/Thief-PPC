// Thief PPC: src\physics\phmoapi.cpp (Dromed.exe module phmoapi.obj), the
// player's motions as the physics sees them: the eye above the head
// submodel, and the offsets the walking motions give the submodels (the
// camera bob; not reconstructed yet, so none).

#include "phmod.h"

// InitPlayerMotion: gEyeLoc 0.8 (config "eyeloc").
static const float kEyeLoc = 0.8f;

mxs_vector PlayerGetEyeOffset(void)
{
    mxs_vector eye = { 0, 0, kEyeLoc };

    return eye;
}

void PlayerMotionGetOffset(int, mxs_vector *offset)
{
    offset->x = offset->y = offset->z = 0;
}
