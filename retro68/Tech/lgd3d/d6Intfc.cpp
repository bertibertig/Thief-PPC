// Thief PPC: lgd3d's interface (x:\prj\tech\libsrc\lgd3d\d6Intfc.cpp):
// start and end of the library and of a frame. In the original every
// lgd3d_ function is here and forwards to the frame, states and
// primitives objects (pcFrame, pcStates, pcRenderBuffer); the port's
// state and primitive functions are in d6Sts_s.cpp and d6Prim_s.cpp
// themselves.

#include "d6_.h"

// Dromed.exe 0x0061CFB0: the device, then the states' defaults and the
// texture manager.
int lgd3d_init(lgd3ds_device_info *info)
{
    if (g_pD6Context != NULL)
        return TRUE;
    if (!D6FrameCreate(info))
        return FALSE;
    D6StatesInit();
    lgd3d_set_znearfar(z_near, z_far);
    return TRUE;
}

// Dromed.exe 0x0061D040
void lgd3d_shutdown(void)
{
    if (g_pD6Context == NULL)
        return;
    D6StatesTerm();
    D6FrameDestroy();
}

// Dromed.exe 0x0061D080; the frame number is the texture manager's clock.
void lgd3d_start_frame(int frame)
{
    if (g_pD6Context == NULL)
        return;
    D6StatesStartFrame(frame);
    D6PrimStartFrame();
    D6FrameStart();
}

// Dromed.exe 0x0061D0A0
void lgd3d_end_frame(void)
{
    if (g_pD6Context != NULL)
        D6FrameEnd();
}

// Dromed.exe 0x0061D850 (cD6Primitives::Clear 0x00628C00). RAVE clears
// the buffers when the frame starts, in the background colour: black.
void lgd3d_clear(int colour)
{
}
