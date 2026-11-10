// Thief PPC: src\sim\plyrmov.cpp (Dromed.exe module plyrmov.obj), the
// player's ground state. The original keeps the ground object (the
// texture's archetype, for footstep sounds) and plays the landing motion
// and sound; the port only knows whether the player stands on something.

#include "phmod.h"

static int s_onGround;

// Dromed.exe 0x0043B030
void PlayerMovementLeaveGround(void)
{
    s_onGround = FALSE;
}

// Dromed.exe 0x0043B060
void PlayerMovementLandOnGround(void)
{
    s_onGround = TRUE;
}

void PlayerMovementSetGroundObj(int onGround)
{
    s_onGround = onGround;
}

int PlayerMovementOnGround(void)
{
    return s_onGround;
}
