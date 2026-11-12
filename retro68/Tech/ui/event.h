// Thief PPC: x:\prj\tech\libsrc\ui\event.h, the ui library's input events
// and region handlers. Only the input binder's part so far: the event
// structs (16 bytes: screen position, type, subtype, 6 bytes of data) and
// the handler calls. The ui library (event.c, region.c, slab.c) is not
// reconstructed yet; Dark/UnportedInput.cpp stands in for it in the game
// mode (critical path step 2).
#ifndef EVENT_H
#define EVENT_H

#include "lg.h"

typedef struct Point {
    short x, y;
} Point;

#define UIEV_DATASIZE 6

typedef struct _ui_event {
    Point pos;
    ulong type;
    short subtype;
    char data[UIEV_DATASIZE];
} uiEvent;

#define UI_EVENT_NULL 0x00000000
#define UI_EVENT_KBD_RAW 0x00000001
#define UI_EVENT_KBD_COOKED 0x00000002
#define UI_EVENT_MOUSE 0x00000004
#define UI_EVENT_MOUSE_MOVE 0x00000008
#define UI_EVENT_JOY 0x00000010
#define ALL_EVENTS 0xFFFFFFFF

typedef struct _ui_raw_key_event {
    Point pos;
    ulong type;
    short scancode;
    uchar action; // KBS_UP or KBS_DOWN
    char pad[UIEV_DATASIZE - 1];
} uiRawKeyEvent;

typedef struct _ui_cooked_key_event {
    Point pos;
    ulong type;
    short code;
    char pad[UIEV_DATASIZE];
} uiCookedKeyEvent;

// action: the mouse library's event bits (MOUSE_LDOWN, ...).
typedef struct _ui_mouse_event {
    Point pos;
    ulong type;
    short action;
    ulong tstamp;
    uchar buttons;
    char pad;
} uiMouseEvent;

typedef struct _ui_joy_event {
    Point pos;
    ulong type;
    short action;
    uchar joynum;
    Point joypos;
    char pad;
} uiJoyEvent;

typedef struct _Region Region;

typedef struct _ui_slab {
    Region *creg; // the slab's root region
} uiSlab;

typedef bool (*uiHandlerProc)(uiEvent *e, Region *r, void *state);

#ifdef __cplusplus
extern "C" {
#endif

errtype uiInstallRegionHandler(Region *r, ulong evmask, uiHandlerProc proc, void *state, int *id);
errtype uiRemoveRegionHandler(Region *r, int id);
errtype uiGetCurrentSlab(uiSlab **slab);
// The mouse is polled every frame: a move event even when it did not move.
errtype uiSetMouseMotionPolling(bool poll);
// cursors.c: the pointer hidden or shown in the rectangle (NULL: the
// screen).
errtype uiHideMouse(void *rect);
errtype uiShowMouse(void *rect);
// Port: the size of the 2D library's canvas (grd_canvas->bm.w/h), which
// is not reconstructed yet.
void uiStandInScreenSize(short *width, short *height);

#ifdef __cplusplus
}
#endif

#endif
