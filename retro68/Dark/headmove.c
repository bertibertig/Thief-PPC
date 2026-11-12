/* Thief PPC: src\sim\headmove.c (Dromed.exe module headmove.obj), the
 * player's head control: mouse look (the pointer's way from the middle of
 * the screen turns and tilts the head, beyond a dead zone) and the
 * keyboard turning (the turn keys set a wanted turn rate the head speeds
 * up to and slows down from).
 *
 * Port: the head's rotation is the player model's heading and head pitch
 * (PhysGetHeadRotation, UnportedInput.cpp), so playerHeadControl, which
 * moves the head's turn onto the body, is not needed. The camera's angle
 * offset that headmoveRelax brings back to level is the head's pitch
 * (the bank has no place in the port's model yet); the heading is on the
 * body in 1.37, so its offset is always 0. */

#include <stdlib.h>

#include "config.h"
#include "headmove.h"
#include "event.h"
#include "kb.h"
#include <math.h>

/* Rates in 1/65536 turns per 1024 ms, times 256 (Dromed.exe 0x006A67E0:
 * decelerate, accelerate, accelerate against the turn, turn rate; the
 * config variables kbd_turn_* change them). */
static int kbd_turn_decelerate = 0x300;
static int kbd_turn_accelerate = 0x200;
static int kbd_turn_reverse_acc = 0x400;
static int kbd_turn_rate = 0x30;

/* Dromed.exe 0x006A67DC, 0x007B3F10: the config's head_speed and
 * head_zone; 0x007B3F14, 0x007B3F18: the ones in use. */
static int head_speed = 0x6000;
static int head_zone;
static int mouse_speed, mouse_zone;
/* Dromed.exe 0x007B3EEC, 0x007B3EF0: the mouse's offsets (mturn, mlook). */
static float rel_pos_x, rel_pos_y;
/* Dromed.exe 0x006A67F0..0x006A6800: the time since the head last moved
 * and the relax timer (-1 idle), the relax mode and its times. */
static int still_time = -1, relax_time = -1;
static int relax_mode, relax_wait, relax_len;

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
    desired = (int)((float)-(kbd_turn_rate << 8) * keyboard_turn);
    if (desired == keyboard_cur_vel)
        final = keyboard_cur_vel;
    else {
        if (desired == 0)
            rate = kbd_turn_decelerate << 8;
        else if ((keyboard_cur_vel > 0 && desired < 0) || (keyboard_cur_vel < 0 && desired > 0))
            rate = kbd_turn_reverse_acc << 8;
        else
            rate = kbd_turn_accelerate << 8;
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

/* Dromed.exe 0x0041A700: the keyboard's turn and, beyond the dead zone,
 * the mouse's offsets onto the head. TRUE if the mouse moved it. */
static int headmoveLookAround(int ms)
{
    sHeadAng ang;
    short width, height;
    int moved;

    PhysGetHeadRotation(&ang);
    ang.tz = (ushort)(ang.tz + headmoveComputeKeyboardTurn(ms));
    if ((float)mouse_zone < fabsf(rel_pos_x) || (float)mouse_zone < fabsf(rel_pos_y)) {
        uiStandInScreenSize(&width, &height);
        ang.tz = (ushort)(long)((float)ang.tz - rel_pos_x * mouse_speed * 50.0f / ((width / 2) * 300.0f));
        ang.ty = (ushort)(long)(rel_pos_y * mouse_speed * 50.0f / ((height / 2) * 200.0f) + (float)ang.ty);
        moved = 1;
    } else
        moved = 0;
    PhysSetHeadRotation(&ang);
    return moved;
}

/* Dromed.exe 0x0041A910: one angle frac of its way to target (the
 * shorter way round). */
static ushort RelaxAngle(ushort angle, ushort target, float frac)
{
    return (ushort)(angle + (long)((short)(ushort)(target - angle) * frac));
}

/* Dromed.exe 0x0041A850 (with 0x0041A8D0): the camera's angle offset
 * frac of its way to level, all of it at 1. */
static void headmoveRelax(float frac)
{
    sHeadAng ang;

    PhysGetHeadRotation(&ang);
    if (frac == 1.0f) {
        ang.tx = 0;
        ang.ty = 0;
    } else {
        ang.tx = RelaxAngle(ang.tx, 0, frac);
        ang.ty = RelaxAngle(ang.ty, 0, frac);
    }
    PhysSetHeadRotation(&ang);
}

/* Dromed.exe 0x0041A950: relax at once, or start relaxing. */
void headmoveReset(int instant)
{
    if (instant) {
        headmoveRelax(1.0f);
        return;
    }
    if (relax_time == -1)
        relax_time = 0;
}

/* Dromed.exe 0x0041A980 */
void headmoveSetup(int mode, int wait, int len)
{
    relax_mode = mode;
    relax_wait = wait;
    relax_len = len;
}

/* Dromed.exe 0x0041A9A0: the config's relax mode (relax_on_move 2,
 * relax_instant 1, else 3: never), head_speed, head_zone and the keyboard
 * turning's rates; the pointer to the middle of the screen. */
void headmoveInit(void)
{
    short width, height;

    if (config_get_raw("relax_on_move", NULL, 0))
        headmoveSetup(2, 750, 400);
    else if (config_get_raw("relax_instant", NULL, 0))
        headmoveSetup(1, 750, 400);
    else
        headmoveSetup(3, 750, 400);
    config_get_int("head_speed", &head_speed);
    config_get_int("head_zone", &head_zone);
    headmoveSetMouseParams(-1, -1);
    uiStandInScreenSize(&width, &height);
    mouse_put_xy(width / 2, height / 2);
    config_get_int("kbd_turn_accelerate", &kbd_turn_accelerate);
    config_get_int("kbd_turn_decelerate", &kbd_turn_decelerate);
    config_get_int("kbd_turn_reverse_acc", &kbd_turn_reverse_acc);
    config_get_int("kbd_turn_rate", &kbd_turn_rate);
}

/* Dromed.exe 0x0041AAA0 */
void headmoveSetRelPosX(float x)
{
    rel_pos_x = x;
}

/* Dromed.exe 0x0041AAB0 */
void headmoveSetRelPosY(float y)
{
    rel_pos_y = y;
}

/* Dromed.exe 0x0041AAC0: negative: the config's. */
void headmoveSetMouseParams(int speed, int zone)
{
    mouse_speed = speed < 0 ? head_speed : speed;
    mouse_zone = zone < 0 ? head_zone : zone;
}

/* Dromed.exe 0x0041AAF0: the head moved (look up/down keys). */
void headmoveTouch(void)
{
    still_time = -1;
    relax_time = -1;
}

/* Dromed.exe 0x0041AB00: once per frame (dark_sim_update_frame): the
 * head looks around, or relaxes over relax_len once it started (lookcenter,
 * or after relax_wait still with relax_instant). Port: relax_on_move
 * (mode 2, the body's velocity) does not start relaxing yet. */
void headmoveCheck(int ms)
{
    if (headmoveLookAround(ms)) {
        still_time = -1;
        relax_time = -1;
        return;
    }
    if (relax_time == -1 && relax_mode != 3 && relax_mode != 2 && still_time > relax_wait)
        relax_time = 0;
    if (relax_time >= 0) {
        if (ms + relax_time >= relax_len) {
            headmoveRelax(1.0f);
            relax_time = -2;
            still_time += ms;
            return;
        }
        headmoveRelax((float)ms / (float)(relax_len - relax_time));
        relax_time += ms;
    }
    still_time += ms;
}
