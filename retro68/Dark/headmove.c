/* Thief PPC: src\sim\headmove.c (Dromed.exe module headmove.obj), the
 * player's head control; here the keyboard turning only: the turn keys
 * set a wanted turn rate the head speeds up to and slows down from, as
 * mouse look would turn it. Mouse look itself is in Unported.cpp. */

#include "headmove.h"

/* Rates in 1/65536 turns per 1024 ms, times 256 (Dromed.exe 0x006A67E0:
 * decelerate, accelerate, accelerate against the turn, turn rate). */
static const int kKbdDecelerate = 0x300;
static const int kKbdAccelerate = 0x200;
static const int kKbdAccelerateChangeDir = 0x400;
static const int kKbdTurnRate = 0x30;

static float keyboard_turn;
static int keyboard_cur_vel;

/* Dromed.exe 0x0041A5E0 */
void headmoveSetKeyboardInput(float turn_rate)
{
    keyboard_turn = turn_rate;
}

/* Dromed.exe 0x0041A5F0 */
void headmoveKeyboardReset(void)
{
    keyboard_turn = 0;
    keyboard_cur_vel = 0;
}

/* Dromed.exe 0x0041A610: the turn of ms milliseconds in 1/65536 turns,
 * the turn rate's start and end of the frame averaged. The camera's zoom
 * divides it (always 1 in the port). */
int headmoveComputeKeyboardTurn(int ms)
{
    int desired, final, rate;

    if (keyboard_turn == 0 && keyboard_cur_vel == 0)
        return 0;
    desired = (int)((float)-(kKbdTurnRate << 8) * keyboard_turn);
    if (desired == keyboard_cur_vel)
        final = keyboard_cur_vel;
    else {
        if (desired == 0)
            rate = kKbdDecelerate << 8;
        else if ((keyboard_cur_vel > 0 && desired < 0) || (keyboard_cur_vel < 0 && desired > 0))
            rate = kKbdAccelerateChangeDir << 8;
        else
            rate = kKbdAccelerate << 8;
        if (desired < keyboard_cur_vel) {
            final = keyboard_cur_vel - rate * ms / 1024;
            if (final < desired)
                final = desired;
        } else {
            final = keyboard_cur_vel + rate * ms / 1024;
            if (final > desired)
                final = desired;
        }
    }
    rate = (keyboard_cur_vel + final) / 2 * ms / 1024;
    keyboard_cur_vel = final;
    return rate;
}
