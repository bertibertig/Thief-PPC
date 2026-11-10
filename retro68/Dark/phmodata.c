/* Thief PPC: src\physics\phmodata.c (Dromed.exe module phmodata.obj), the
 * player motions: how long each takes to blend in, how long it is held
 * and where it moves the head (0), foot (1) and body (2) submodels.
 * Dromed.exe 0x006DC6C8, 17 entries of 1.37 (no crouched weapon swing). */

#include "phmodata.h"

const sPlayerMotionData PlayerMotionTable[kMoNumMotions] = {
    /* Stand */
    { kMoNormal, 0.8f, 0.0f, 1, { { 0, { 0, 0, 0 } } } },
    { kMoStrideLeft, 0.6f, 0.01f, 1, { { 0, { 0, -0.1f, -0.4f } } } },
    { kMoStrideRight, 0.6f, 0.01f, 1, { { 0, { 0, 0.1f, -0.4f } } } },
    /* Crouch */
    { kMoCrouch, 0.8f, 0.0f, 2, { { 0, { 0, 0, -2.02f } }, { 2, { 0, 0, -1.0f } } } },
    { kMoCrawlLeft, 0.6f, 0.01f, 2, { { 0, { 0, -0.15f, -2.5f } }, { 2, { 0, 0, -1.0f } } } },
    { kMoCrawlRight, 0.6f, 0.01f, 2, { { 0, { 0, 0.15f, -2.5f } }, { 2, { 0, 0, -1.0f } } } },
    /* Body carry */
    { kMoWithBody, 0.8f, 0.0f, 1, { { 0, { 0, 0, -0.8f } } } },
    { kMoWithBodyLeft, 0.6f, 0.01f, 1, { { 0, { 0, -0.5f, -1.5f } } } },
    { kMoWithBodyRight, 0.6f, 0.01f, 1, { { 0, { 0, 0.15f, -1.1f } } } },
    /* General */
    { kMoJumpLand, 0.0f, 0.1f, 1, { { 0, { 0, 0, -0.5f } } } },
    { kMoWeaponSwing, 0.6f, 0.01f, 1, { { 0, { 0.8f, 0, 0 } } } },
    /* Leaning */
    { kMoLeanLeft, 1.5f, 0.0f, 1, { { 0, { 0, 2.2f, 0 } } } },
    { kMoLeanRight, 1.5f, 0.0f, 1, { { 0, { 0, -2.2f, 0 } } } },
    { kMoLeanForward, 1.5f, 0.0f, 1, { { 0, { 2.2f, 0, 0 } } } },
    /* Crouched leaning */
    { kMoCrouchLeanLeft, 1.5f, 0.0f, 2, { { 0, { 0, 1.7f, -2.0f } }, { 2, { 0, 0, -1.0f } } } },
    { kMoCrouchLeanRight, 1.5f, 0.0f, 2, { { 0, { 0, -1.7f, -2.0f } }, { 2, { 0, 0, -1.0f } } } },
    { kMoCrouchLeanForward, 1.5f, 0.0f, 2, { { 0, { 1.7f, 0, -2.0f } }, { 2, { 0, 0, -1.0f } } } },
};
