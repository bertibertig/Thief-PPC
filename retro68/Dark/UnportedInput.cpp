// Thief PPC: stand-ins for what the input binder needs from libraries
// that are not reconstructed yet, for the game mode (critical path step
// 2): the ui library's region handlers on the screen's root region
// (event.c, region.c, slab.c), kbsys' key states, mousesys' pointer, and
// the physics' rotational control of the player's head (phcore.cpp).
//
// The window messages become ui events as the Windows kbsys and mousesys
// make them: a key's scan code (0x80 added for the extended keys; auto
// repeat dropped, kbsys reports the transitions only), the mouse buttons,
// and with motion polling a move event every frame.

#include <math.h>
#include <string.h>

#include "event.h"
#include "headmove.h"
#include "kb.h"
#include "phmod.h"
#include "thief_platform.h"
#include "UnportedInput.h"

struct _Region {
    int unused;
};

#define MAX_HANDLERS 8

static Region s_root;
static uiSlab s_slab = { &s_root };
static struct {
    ulong mask;
    uiHandlerProc proc;
    void *state;
    int id;
} s_handlers[MAX_HANDLERS];
static int s_numHandlers, s_nextId = 1;
static int s_pollMotion;
static short s_screenW = 640, s_screenH = 480;
static uchar s_keyDown[256];

uchar mouseMask = 0xFF;

// ---------------------------------------------------------------- ui

errtype uiInstallRegionHandler(Region *r, ulong evmask, uiHandlerProc proc, void *state, int *id)
{
    (void)r;
    if (s_numHandlers == MAX_HANDLERS)
        return ERR_NOMEM;
    s_handlers[s_numHandlers].mask = evmask;
    s_handlers[s_numHandlers].proc = proc;
    s_handlers[s_numHandlers].state = state;
    s_handlers[s_numHandlers].id = s_nextId;
    *id = s_nextId++;
    ++s_numHandlers;
    return OK;
}

errtype uiRemoveRegionHandler(Region *r, int id)
{
    int i;

    (void)r;
    for (i = 0; i < s_numHandlers; ++i)
        if (s_handlers[i].id == id) {
            memmove(&s_handlers[i], &s_handlers[i + 1], (s_numHandlers - i - 1) * sizeof(s_handlers[0]));
            --s_numHandlers;
            return OK;
        }
    return ERR_NOEFFECT;
}

errtype uiGetCurrentSlab(uiSlab **slab)
{
    *slab = &s_slab;
    return OK;
}

errtype uiSetMouseMotionPolling(bool poll)
{
    s_pollMotion = poll;
    return OK;
}

errtype uiHideMouse(void *rect)
{
    (void)rect;
    ShowCursor(FALSE);
    return OK;
}

errtype uiShowMouse(void *rect)
{
    (void)rect;
    ShowCursor(TRUE);
    return OK;
}

void uiStandInScreenSize(short *width, short *height)
{
    *width = s_screenW;
    *height = s_screenH;
}

// The newest handler first, until one takes the event.
static void Dispatch(uiEvent *event)
{
    int i;

    for (i = s_numHandlers - 1; i >= 0; --i)
        if ((s_handlers[i].mask & event->type) && s_handlers[i].proc(event, &s_root, s_handlers[i].state))
            return;
}

// ---------------------------------------------------------------- kbsys, mousesys

uchar kb_state(uchar code)
{
    return s_keyDown[code] ? KBS_DOWN : KBS_UP;
}

void kb_flush(void)
{
}

errtype mouse_put_xy(short x, short y)
{
    SetCursorPos(x, y);
    return OK;
}

errtype mouse_get_xy(short *x, short *y)
{
    POINT pointer;

    if (!GetCursorPos(&pointer))
        pointer.x = pointer.y = 0;
    *x = (short)pointer.x;
    *y = (short)pointer.y;
    return OK;
}

static void MouseEvent(ulong type, short action, LPARAM lParam, WPARAM wParam)
{
    uiMouseEvent event;

    memset(&event, 0, sizeof(event));
    event.pos.x = (short)LOWORD(lParam);
    event.pos.y = (short)HIWORD(lParam);
    event.type = type;
    event.action = action;
    event.tstamp = GetTickCount();
    event.buttons = (uchar)((wParam & MK_LBUTTON ? 1 : 0) | (wParam & MK_RBUTTON ? 2 : 0));
    Dispatch((uiEvent *)&event);
}

// ---------------------------------------------------------------- port

void UnportedInputSetScreen(short width, short height)
{
    s_screenW = width;
    s_screenH = height;
}

void UnportedInputMessage(const MSG *message)
{
    uiRawKeyEvent key;
    UINT scan;
    int down;

    switch (message->message) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP:
        down = message->message == WM_KEYDOWN || message->message == WM_SYSKEYDOWN;
        // Auto repeat: kbsys reports transitions only.
        if (down && (message->lParam & 0x40000000))
            return;
        scan = (UINT)(message->lParam >> 16) & 0x7F;
        if (scan == 0)
            scan = MapVirtualKeyA((UINT)message->wParam, 0) & 0x7F;
        if (message->lParam & 0x01000000)
            scan |= KBC_EXTENDED;
        if (scan == 0 || s_keyDown[scan] == down)
            return;
        s_keyDown[scan] = (uchar)down;
        memset(&key, 0, sizeof(key));
        key.type = UI_EVENT_KBD_RAW;
        key.scancode = (short)scan;
        key.action = down ? KBS_DOWN : KBS_UP;
        Dispatch((uiEvent *)&key);
        break;
    case WM_LBUTTONDOWN:
        MouseEvent(UI_EVENT_MOUSE, MOUSE_LDOWN, message->lParam, message->wParam);
        break;
    case WM_LBUTTONUP:
        MouseEvent(UI_EVENT_MOUSE, MOUSE_LUP, message->lParam, message->wParam);
        break;
    case WM_RBUTTONDOWN:
        MouseEvent(UI_EVENT_MOUSE, MOUSE_RDOWN, message->lParam, message->wParam);
        break;
    case WM_RBUTTONUP:
        MouseEvent(UI_EVENT_MOUSE, MOUSE_RUP, message->lParam, message->wParam);
        break;
    }
}

// ---------------------------------------------------------------- phcore

// The head's controlled rotation, rad/s about x (bank) and y (pitch).
static float s_rotRate[3];

void PhysAxisControlSubModRotationalVelocity(int submod, int axis, float speed)
{
    (void)submod;
    if (axis >= 0 && axis < 3)
        s_rotRate[axis] = speed;
}

void PhysStopControlRotationalVelocity(void)
{
    s_rotRate[0] = s_rotRate[1] = s_rotRate[2] = 0.0f;
}

void PhysZeroRotationalVelocity(void)
{
    PhysStopControlRotationalVelocity();
}

#define HEAD_PITCH_LIMIT 89.0f

void PhysGetHeadRotation(sHeadAng *ang)
{
    ang->tx = 0;
    ang->ty = (ushort)(short)(long)(g_pPlayerModel->headPitch * (65536.0f / 360.0f));
    ang->tz = (ushort)(long)(g_pPlayerModel->heading * (65536.0f / 360.0f));
}

void PhysSetHeadRotation(const sHeadAng *ang)
{
    float pitch = (short)ang->ty * (360.0f / 65536.0f);

    if (pitch > HEAD_PITCH_LIMIT)
        pitch = HEAD_PITCH_LIMIT;
    else if (pitch < -HEAD_PITCH_LIMIT)
        pitch = -HEAD_PITCH_LIMIT;
    g_pPlayerModel->headPitch = pitch;
    g_pPlayerModel->heading = ang->tz * (360.0f / 65536.0f);
}

void UnportedInputFrame(ulong ms)
{
    uiMouseEvent event;
    short x, y;

    if (s_pollMotion) {
        mouse_get_xy(&x, &y);
        memset(&event, 0, sizeof(event));
        event.pos.x = x;
        event.pos.y = y;
        event.type = UI_EVENT_MOUSE_MOVE;
        event.action = MOUSE_MOTION;
        event.tstamp = GetTickCount();
        Dispatch((uiEvent *)&event);
    }
    // The head's controlled pitch (the bank has no place in the port's
    // model yet).
    if (g_pPlayerModel != NULL && s_rotRate[1] != 0.0f) {
        float pitch = g_pPlayerModel->headPitch + s_rotRate[1] * ms * (0.001f * 180.0f / 3.14159265f);

        g_pPlayerModel->headPitch =
            pitch > HEAD_PITCH_LIMIT ? HEAD_PITCH_LIMIT : pitch < -HEAD_PITCH_LIMIT ? -HEAD_PITCH_LIMIT : pitch;
    }
}
