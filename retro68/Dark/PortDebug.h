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
//
// Script commands (autotest scripts on the Mac, THIEF_HOST_SCRIPT on the
// host):
//
//   goto X,Y,Z[,H,P,B]   move the camera there
//   where                log the camera and its cell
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
// ppc_location: TRUE and the position when set.
int PortDebugStartLocation(sPortDebugCamera *camera);
// The test camera, logged with the cell it is in.
void PortDebugSetCamera(const sPortDebugCamera *camera, const char *why);
// NULL until a mission is loaded.
const sPortDebugCamera *PortDebugCamera(void);
// "x,y,z[,h,p,b]": TRUE when at least the position was there.
int PortDebugParseLocation(const char *text, sPortDebugCamera *camera);

#endif
