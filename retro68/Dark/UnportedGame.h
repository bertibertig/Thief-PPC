// Thief PPC: stand-ins for the game mode's screen, camera and scene
// (UnportedGame.cpp) until scrnman, camera.c and the renderer's
// cam_render_scene are reconstructed, and for the game shell (wgshell.cpp)
// until appcore and the game shell are.
#ifndef UNPORTED_GAME_H
#define UNPORTED_GAME_H

#include "ddraw.h"

// The display the game shell made and its primary surface (replaced when
// the game mode changes the screen's size).
void UnportedGameDisplay(IDirectDraw **directDraw, IDirectDrawSurface **primary);
// TRUE while the game mode's screen is set.
int UnportedGameModeRuns(void);
// The game shell (IID_IGameShell) with the window and the display:
// BeginFrame, EndFrame, PumpEvents (the window messages, WM_QUIT ends the
// loop's modes). Before the aggregate's init.
void UnportedGameShellCreate(void);
// The port's commands (ppc_renderer and its key), after InitIBVars.
void UnportedGameCommandsInit(void);
// The autotest's "renderer [toggle|software|hardware]".
int UnportedRendererCommand(const char *arg);

// scrnman.cpp / scrnmode.cpp: the game mode's screen (game_screen_size)
// and renderer (game_hardware) set on entering the mode, shut down on
// leaving it; a frame's start and end; the draw canvas locked for the
// scene.
void ScrnStandInSetMode(void);
void ScrnStandInTerm(void);
void ScrnStandInGetSize(short *width, short *height);
void ScrnStartFrame(void);
void ScrnEndFrame(void);
void ScrnLockDrawCanvas(void);
void ScrnUnlockDrawCanvas(void);

// After camera.c's CameraUpdate(gPlayerCam) in the player's frame: a goto
// or the start position (PortDebug.h) places the player (its object and
// its physics) with its eye there; the free camera flies; otherwise the
// renderer's camera is the player's camera.
void UnportedCameraFrame(void);
// rendloop.c's cam_render_scene: the cell motion, animated lights and
// objects, then the portal renderer from the camera.
void CamRenderScene(void);

#endif
