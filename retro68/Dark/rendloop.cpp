// Thief PPC: src\render\rendloop.c (Dromed.exe module rendloop.obj), the
// renderer's loop clients. "Render Client" (game mode) draws each frame
// from the player's camera into the locked draw canvas; with lgd3d the
// scene is drawn before the canvas is locked (or already at the frame's
// start, g_render_on_begin_frame). "Render Base Mode Client" (base mode)
// takes the renderer's database, init and palette messages.
//
// Not reconstructed yet: the screen overlays, the particle groups, the
// inventory renderer's queue, the star field, the water colors, the
// mission palette (MissionPalSet), the pre-draw callback, the frame
// statistics (show_stats, the texture manager's), the dynamic lights,
// and everything of the Render Base Mode Client (RendererInit,
// TextureArchetypesInit, RendererDBMessage, RendererPalChange). The
// scene itself is drawn by the port's stand-in for cam_render_scene
// (UnportedGame.cpp).

#include "loopids.h"

#include "loopapi.h"
#include "loopmsg.h"
#include "objloop.h"
#include "porthw.h"
#include "simstate.h"
#include "thief_platform.h"
#include "UnportedGame.h"

DEFINE_LG_GUID(LOOPID_Render, 0x32B);
DEFINE_LG_GUID(LOOPID_RenderBase, 0x32C);

// 0x007CC4DC.. the frame's times (tm_get_millisec_unrecorded).
static ulong s_FrameStart, s_FrameEnd, s_RenderStart, s_RenderEnd, s_LastRenderEnd;
static int s_RendloopCounter; // _rendloop_counter
int g_render_on_begin_frame;  // 0 in 1.37 unless set by a command
ulong g_frame_time;           // _frame_time

// Dromed.exe 0x00440280
static void RenderStartFrame(void)
{
    s_FrameStart = GetTickCount();
    porthw_start_frame(++s_RendloopCounter);
}

// Dromed.exe 0x00440390
static void RenderEndFrame(void)
{
    s_FrameEnd = GetTickCount();
}

// Dromed.exe 0x004402B0: the scene from the player's camera; with lgd3d
// the frame ends there.
static void RenderFrame(void)
{
    s_RenderStart = GetTickCount();
    CamRenderScene();
    s_RenderEnd = GetTickCount();
}

// Dromed.exe 0x0043FF90: the scene's time, the time since the last
// scene, the frame's time outside the loop (the statistics' displays left
// out).
static void RenderStats(ulong render, ulong between, ulong outside)
{
    (void)between;
    (void)outside;
    g_frame_time = render;
}

// Dromed.exe 0x0043FDB0
static eLoopMessageResult RenderReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    switch (message) {
    case kMsgBeginFrame:
        RenderStartFrame();
        if (g_lgd3d && g_render_on_begin_frame && SimStateCheckFlags(kSimRender))
            RenderFrame();
        break;
    case kMsgNormalFrame:
        if (!SimStateCheckFlags(kSimRender))
            break;
        if (g_lgd3d && !g_render_on_begin_frame)
            RenderFrame();
        ScrnLockDrawCanvas();
        if (!g_lgd3d)
            RenderFrame();
        RenderStats(s_RenderEnd - s_RenderStart, s_RenderStart - s_LastRenderEnd, s_FrameStart - s_FrameEnd);
        s_LastRenderEnd = s_RenderEnd;
        ScrnUnlockDrawCanvas();
        break;
    case kMsgEndFrame:
        RenderEndFrame();
        break;
    case kMsgEnd:
        delete (tLoopClientData *)context;
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x0043FD80
static ILoopClient *RenderClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(RenderReceiveMessage, context, desc);
}

// Dromed.exe 0x006AE658
const sLoopClientDesc RenderLoopClientDesc = {
    &LOOPID_Render,
    "Render Client",
    0x4000,
    kMsgEnd | kMsgsFrame | kMsgsMode | kMsgAppInit | kMsgAppTerm,
    kLCF_Callback,
    { RenderClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainAfter, &LOOPID_SimLoop }, kMsgsFrame },
        { { kConstrainAfter, &LOOPID_ScrnMan }, kMsgsFrame | kMsgsMode },
    }
};

// Dromed.exe 0x00440420 (see above)
static eLoopMessageResult RenderBaseReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    if (message == kMsgEnd)
        delete (tLoopClientData *)context;
    return kLoopDispatchContinue;
}

// Dromed.exe 0x004403F0
static ILoopClient *RenderBaseClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(RenderBaseReceiveMessage, context, desc);
}

// Dromed.exe 0x006AE6C8
const sLoopClientDesc RenderBaseLoopClientDesc = {
    &LOOPID_RenderBase,
    "Render Base Mode Client",
    0x4000,
    kMsgEnd | kMsgLoad | kMsgAppInit | kMsgAppTerm | kMsgVisual,
    kLCF_Callback,
    { RenderBaseClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainAfter, &LOOPID_ObjSys }, kMsgLoad | kMsgAppInit },
    }
};
