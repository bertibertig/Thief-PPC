/* Thief PPC: headmove.h, the player's head control (headmove.c). */

#ifndef THIEF_HEADMOVE_H
#define THIEF_HEADMOVE_H

#ifdef __cplusplus
extern "C" {
#endif

void headmoveSetKeyboardInput(float turn_rate);
void headmoveKeyboardReset(void);
int headmoveComputeKeyboardTurn(int ms);

#ifdef __cplusplus
}
#endif

#endif
