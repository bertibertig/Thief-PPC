/* Thief PPC: headmove.h, the player's head control (headmove.c). */

#ifndef THIEF_HEADMOVE_H
#define THIEF_HEADMOVE_H

#include "lg.h"

#ifdef __cplusplus
extern "C" {
#endif

void headmoveSetKeyboardInput(float turn_rate);
void headmoveKeyboardReset(void);
int headmoveComputeKeyboardTurn(int ms);
void headmoveInit(void);
void headmoveSetup(int mode, int wait, int len);
void headmoveReset(int instant);
void headmoveSetRelPosX(float x);
void headmoveSetRelPosY(float y);
void headmoveSetMouseParams(int speed, int zone);
void headmoveTouch(void);
void headmoveCheck(int ms);

/* mxs_angvec: 1/65536 turns about x (bank), y (pitch, down positive), z
 * (heading, left positive). */
typedef struct {
    ushort tx, ty, tz;
} sHeadAng;

/* Port stand-ins (UnportedInput.cpp) for PhysGet/SetSubModRotation of the
 * player's head: the model's heading and head pitch. */
void PhysGetHeadRotation(sHeadAng *ang);
void PhysSetHeadRotation(const sHeadAng *ang);

#ifdef __cplusplus
}
#endif

#endif
