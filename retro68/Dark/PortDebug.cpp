// Thief PPC: test hooks of the port (see PortDebug.h). No original code.

#include "PortDebug.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "thief_autotest.h"

static sPortDebugCamera s_Camera;
static int s_bCameraSet;
static ulong s_nCameraSerial;
static int s_nBenchFrames, s_nBenchTotal;

int PortDebugParseLocation(const char *text, sPortDebugCamera *camera)
{
    float v[6] = { 0, 0, 0, 0, 0, 0 };
    int n = sscanf(text, "%f,%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]);

    if (n < 3)
        return FALSE;
    camera->pos.x = v[0];
    camera->pos.y = v[1];
    camera->pos.z = v[2];
    camera->heading = v[3];
    camera->pitch = v[4];
    camera->bank = v[5];
    return TRUE;
}

void PortDebugSetCamera(const sPortDebugCamera *camera, const char *why)
{
    Location loc;

    s_Camera = *camera;
    s_bCameraSet = TRUE;
    ++s_nCameraSerial;
    loc.vec = camera->pos;
    loc.cell = -1;
    loc.hint = -1;
    // The same text as tools/thiefcam.py show, plus the cell.
    ThiefLogAlways("camera (%s): %.2f %.2f %.2f  %.1f %.1f %.1f  cell %d", why, camera->pos.x, camera->pos.y,
                   camera->pos.z, camera->heading, camera->pitch, camera->bank, ComputeCellForLocation(&loc));
}

void PortDebugMoveCamera(const sPortDebugCamera *camera)
{
    s_Camera = *camera;
    s_bCameraSet = TRUE;
}

int PortDebugBenchFrames(int *total)
{
    if (total)
        *total = s_nBenchTotal;
    return s_nBenchFrames;
}

void PortDebugBenchFrame(void)
{
    if (s_nBenchFrames > 0)
        --s_nBenchFrames;
}

ulong PortDebugCameraSerial(void)
{
    return s_nCameraSerial;
}

const sPortDebugCamera *PortDebugCamera(void)
{
    return s_bCameraSet ? &s_Camera : NULL;
}

int PortDebugMission(void)
{
    int mission = 0;

    if (!config_get_int("ppc_mission", &mission))
        return 0;
    return mission;
}

int PortDebugStartLocation(sPortDebugCamera *camera)
{
    char text[96];

    return config_get_raw("ppc_location", text, sizeof(text)) && PortDebugParseLocation(text, camera);
}

static int GameCommand(const char *command, const char *argument)
{
    sPortDebugCamera camera;

    if (strcmp(command, "goto") == 0) {
        if (!PortDebugParseLocation(argument, &camera))
            return FALSE;
        PortDebugSetCamera(&camera, "goto");
        return TRUE;
    }
    if (strcmp(command, "bench") == 0) {
        s_nBenchTotal = s_nBenchFrames = atoi(argument);
        ThiefLogAlways("bench: %d frames, one turn", s_nBenchFrames);
        return TRUE;
    }
    if (strcmp(command, "where") == 0) {
        if (s_bCameraSet)
            PortDebugSetCamera(&s_Camera, "where");
        else
            ThiefLogAlways("camera: no mission loaded");
        return TRUE;
    }
    return FALSE;
}

void PortDebugInit(void)
{
    sPortDebugCamera camera;
    int mission = PortDebugMission();

    ThiefAutotestSetGameCommands(GameCommand);
    if (mission > 0)
        ThiefLogAlways("debug: ppc_mission %d (no intro, menus, briefing)", mission);
    if (PortDebugStartLocation(&camera))
        ThiefLogAlways("debug: ppc_location %.2f,%.2f,%.2f,%.1f,%.1f,%.1f", camera.pos.x, camera.pos.y, camera.pos.z,
                       camera.heading, camera.pitch, camera.bank);
}
