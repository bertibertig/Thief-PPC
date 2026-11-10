/* Thief PPC: phmoapi.h/phmodata.h, the player motions (phmodata.c,
 * phmotion.cpp, phmoapi.cpp). */

#ifndef THIEF_PHMODATA_H
#define THIEF_PHMODATA_H

#ifdef __cplusplus
extern "C" {
#endif

/* ePlayerMotion as in 1.37 (Thief 2 adds kMoWeaponSwingCrouch after
 * kMoWeaponSwing). */
enum ePlayerMotion {
    kMoInvalid = -1,
    kMoNormal,
    kMoStrideLeft,
    kMoStrideRight,
    kMoCrouch,
    kMoCrawlLeft,
    kMoCrawlRight,
    kMoWithBody,
    kMoWithBodyLeft,
    kMoWithBodyRight,
    kMoJumpLand,
    kMoWeaponSwing,
    kMoLeanLeft,
    kMoLeanRight,
    kMoLeanForward,
    kMoCrouchLeanLeft,
    kMoCrouchLeanRight,
    kMoCrouchLeanForward,
    kMoNumMotions,
    kMoDisable = 1000,
    kMoEnable
};

/* The head, foot and body submodels move with the motions. */
#define PLAYER_MOTION_SUBMODELS 3

typedef struct {
    short submod;
    float vec[3];
} sPlayerMotionOffset;

typedef struct {
    int motion;
    float duration;
    float holdLen;
    short numOffsets;
    sPlayerMotionOffset offset[PLAYER_MOTION_SUBMODELS];
} sPlayerMotionData;

extern const sPlayerMotionData PlayerMotionTable[kMoNumMotions];

#ifdef __cplusplus
}
#endif

#endif
