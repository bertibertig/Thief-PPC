// Thief PPC: test hooks of the port, no original counterpart. They put
// the camera (later the player) at a test position of a mission so that
// single places can be compared with the reference, which gets there with
// tools/thiefref.sh goto/THIEFREF_AT (tests/locations/<mission>.txt,
// tools/thiefcam.py).
//
// Config variables (any config file or the command line, e.g. through
// tools/machw.py autotest --set command_line="ppc_mission=1 ppc_location=..."):
//
//   ppc_mission N      straight into mission N: no intro, menus, briefing
//   ppc_location X,Y,Z[,HEADING,PITCH,BANK]
//                      camera at this position after the mission is loaded
//                      (eye, degrees; tools/thiefcam.py line MISSION NAME)
//   ppc_fly            the free camera instead of the player
//
// Script commands (autotest scripts on the Mac, THIEF_HOST_SCRIPT on the
// host):
//
//   goto X,Y,Z[,H,P,B]   move the camera there (the player: its eye; it
//                        then falls to the floor as in the reference)
//   where                log the camera and its cell, and the player
//   room                 log the player's room (rooms.cpp) and the room
//                        its position is in
//   fly 1|0              free camera without physics, or the player
//   obj N                log the object's position, physics model (a
//                        sphere's velocity, awake or asleep), door state
//                        and drawn position
//   push N X Y Z         give the object's model a velocity (it wakes up,
//                        flies, falls, bounces and falls asleep, phcore.cpp)
//   launch N X,Y,Z [P]   put the object's model there and launch it along
//                        its facing with power P (0: it drops)
//   phys                 log the awake models (position, velocity)
//   phystrace N          log object N's simulation every physics frame
//                        (sim time, position, velocity) and its falling
//                        asleep; 0: off
//   door N open|close|toggle
//                        start the door moving (doorphys.cpp)
//   frob N               the player frobs the object in the world
//                        (FrobWorldEnd to its scripts)
//   bench N              turn the camera once around in N frames and log
//                        the frames' average time (game mode)
//
// In the game mode the movement keys walk the player (physics, phcore.cpp)
// or, with fly, the free camera (Unported.cpp); goto puts it back on a
// test position.
#ifndef PORTDEBUG_H
#define PORTDEBUG_H

#include "wrdb.h"

struct sPortDebugCamera {
    mxs_vector pos;
    float heading, pitch, bank;
};

// After the config is read.
void PortDebugInit(void);
// ppc_mission, 0 when not set.
int PortDebugMission(void);
// fly / ppc_fly: the free camera instead of the player.
int PortDebugFly(void);
int PortDebugFrameMs(void);
// The seed RandInit (rand.cpp) takes instead of the clock: ppc_rand_seed
// N, else a fixed one under ppc_mission so test runs repeat; FALSE: the
// clock's, as in the original.
int PortDebugRandSeed(ulong *seed);
// ppc_location: TRUE and the position when set.
int PortDebugStartLocation(sPortDebugCamera *camera);
// The test camera, logged with the cell it is in.
void PortDebugSetCamera(const sPortDebugCamera *camera, const char *why);
// NULL until a mission is loaded.
const sPortDebugCamera *PortDebugCamera(void);
// Moves the camera without logging (the game mode's free camera).
void PortDebugMoveCamera(const sPortDebugCamera *camera);
// Counts PortDebugSetCamera calls (goto, start): the game mode logs the
// next frame's numbers after each.
ulong PortDebugCameraSerial(void);
// Frames of a running bench command still to draw (the game mode turns
// the camera by 360/N degrees per frame and calls PortDebugBenchFrame).
int PortDebugBenchFrames(int *total);
void PortDebugBenchFrame(void);
// "x,y,z[,h,p,b]": TRUE when at least the position was there.
int PortDebugParseLocation(const char *text, sPortDebugCamera *camera);
// Unported.cpp: the renderer switch (toggle, software, hardware) for the
// next frame of the game mode.
int UnportedRendererCommand(const char *arg);

#endif
