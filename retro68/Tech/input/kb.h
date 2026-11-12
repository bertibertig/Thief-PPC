// Thief PPC: x:\prj\tech\libsrc\input\kb.h, kbcook.h, kbcntry.h and
// mouse.h: the input library's keyboard and mouse interface as the input
// binder uses it. Codes are PC set 1 scan codes, 0x80 added for the
// extended (E0) keys, as the Windows build's kbsys makes them from the
// window messages. kbsys and mousesys are not reconstructed yet: the
// game mode stand-in (Dark/UnportedInput.cpp) keeps the key states and
// the pointer.
#ifndef KB_H
#define KB_H

#include "lg.h"

#define KBS_UP 0
#define KBS_DOWN 1

#define KBC_EXTENDED 0x80

typedef struct {
    uchar code;
    uchar state;
} kbs_event;

// The cooked key codes: an ASCII code or a scan code (special) in the low
// byte, the flags above it.
#define KB_CNV_TBLSIZE 0xE0
#define CNV_CTRL (1 << 9)
#define CNV_ALT (1 << 10)
#define CNV_SPECIAL (1 << 11)
#define CNV_SHIFT (1 << 12)
#define CNV_2ND (1 << 13)
#define CNV_NUM (1 << 14)  // keypad: affected by num lock
#define CNV_CAPS (1 << 15) // affected by caps lock
#define KB_FLAG_DOWN (1 << 8)
#define KB_FLAG_CTRL CNV_CTRL
#define KB_FLAG_ALT CNV_ALT
#define KB_FLAG_SPECIAL CNV_SPECIAL
#define KB_FLAG_SHIFT CNV_SHIFT
#define KB_FLAG_2ND CNV_2ND

// kbcntry.c: the countries.
enum {
    KBC_US,
    KBC_FR,
    KBC_GR,
    KBC_UK,
    KBC_CF,
    KBC_IT,
    KBC_SP,
    KBC_CNTRY
};

// The mouse library's event bits.
#define MOUSE_MOTION 1
#define MOUSE_LDOWN 2
#define MOUSE_LUP 4
#define MOUSE_RDOWN 8
#define MOUSE_RUP 16
#define MOUSE_CDOWN 32
#define MOUSE_CUP 64

#ifdef __cplusplus
extern "C" {
#endif

// kbasctab.cpp: per scan code the cooked code unshifted, shifted and with
// the right Alt key.
extern ushort kb_cnv_table[KB_CNV_TBLSIZE][3];

// kbcntry.c
bool kb_set_country(uchar country);
uchar kb_get_country(void);

// kbsys (stand-in): whether the key is down; the queue emptied.
uchar kb_state(uchar code);
void kb_flush(void);

// mousesys (stand-in)
errtype mouse_put_xy(short x, short y);
errtype mouse_get_xy(short *x, short *y);
// mousesys' event mask: bit 0 lets mouse_put_xy make a motion event.
extern uchar mouseMask;

#ifdef __cplusplus
}
#endif

#endif
