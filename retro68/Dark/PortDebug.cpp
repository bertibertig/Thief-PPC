// Thief PPC: test hooks of the port (see PortDebug.h). No original code.

#include "PortDebug.h"
#include "lgd3d.h"
#include "portal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "appagg.h"
#include "iobjsys.h"
#include "objpos.h"
#include "phmod.h"
#include "playrobj.h"
#include "room.h"
#include "rooms.h"
#include "thief_autotest.h"

static sPortDebugCamera s_Camera;
static int s_bCameraSet;
static ulong s_nCameraSerial;
static int s_nBenchFrames, s_nBenchTotal;
static int s_bFly;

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

static void LogCamera(const sPortDebugCamera *camera, const char *why)
{
    Location loc;

    loc.vec = camera->pos;
    loc.cell = -1;
    loc.hint = -1;
    // The same text as tools/thiefcam.py show, plus the cell.
    ThiefLogAlways("camera (%s): %.2f %.2f %.2f  %.1f %.1f %.1f  cell %d", why, camera->pos.x, camera->pos.y,
                   camera->pos.z, camera->heading, camera->pitch, camera->bank, ComputeCellForLocation(&loc));
}

// A new camera position (a goto, the start): the player is put there.
void PortDebugSetCamera(const sPortDebugCamera *camera, const char *why)
{
    s_Camera = *camera;
    s_bCameraSet = TRUE;
    ++s_nCameraSerial;
    LogCamera(camera, why);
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

// ppc_frame_ms N: each frame at least N ms (the PowerBook's frame times
// on a fast machine).
static int s_nFrameMs;

int PortDebugFrameMs(void)
{
    return s_nFrameMs;
}

int PortDebugRandSeed(ulong *seed)
{
    int n;

    if (config_get_int("ppc_rand_seed", &n)) {
        *seed = (ulong)n;
        return TRUE;
    }
    if (PortDebugMission() > 0) {
        *seed = 0x3039;
        return TRUE;
    }
    return FALSE;
}

int PortDebugFly(void)
{
    return s_bFly;
}

int PortDebugStartLocation(sPortDebugCamera *camera)
{
    char text[96];

    return config_get_raw("ppc_location", text, sizeof(text)) && PortDebugParseLocation(text, camera);
}

// "room": the player's room as the room system has it, and the room its
// position is in (RoomFromPoint).
static void LogPlayerRoom(void)
{
    IObjectSystem *objSys;
    const Position *pos;
    cRoom *room;
    cRoom *pointRoom = NULL;
    const char *name;

    if (g_pRooms == NULL || gPlayerObj == 0) {
        ThiefLogAlways("room: no player");
        return;
    }
    room = g_pRooms->GetObjRoom(gPlayerObj);
    pos = ObjPosGet(gPlayerObj);
    if (pos != NULL)
        pointRoom = g_pRooms->RoomFromPoint(pos->loc.vec);
    if (room == NULL) {
        ThiefLogAlways("room: player %d in none (of %d), point in %d", gPlayerObj, g_pRooms->GetNumRooms(),
                       pointRoom != NULL ? pointRoom->GetRoomID() : -1);
        return;
    }
    objSys = AppGetObj(IObjectSystem);
    name = objSys->GetName(room->GetObjID());
    ThiefLogAlways("room: player %d in room %d (obj %d %s), point in %d", gPlayerObj, room->GetRoomID(),
                   room->GetObjID(), name != NULL ? name : "-", pointRoom != NULL ? pointRoom->GetRoomID() : -1);
    SafeRelease(objSys);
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
            LogCamera(&s_Camera, "where");
        else
            ThiefLogAlways("camera: no mission loaded");
        if (g_pPlayerModel != NULL && !s_bFly) {
            const sPhysModel *model = g_pPlayerModel;

            ThiefLogAlways("player: %.2f %.2f %.2f  velocity %.2f %.2f %.2f  %s, foot contacts %d",
                           model->pos.loc.vec.x, model->pos.loc.vec.y, model->pos.loc.vec.z, model->velocity.x,
                           model->velocity.y, model->velocity.z, PlayerMovementOnGround() ? "on the ground" : "in the air",
                           model->sub[PLAYER_FOOT].numFace);
        }
        return TRUE;
    }
    if (strcmp(command, "room") == 0) {
        LogPlayerRoom();
        return TRUE;
    }
    if (strcmp(command, "hwdebug") == 0) {
        portal_hw_debug = atoi(argument);
        lgd3d_sync_mode = portal_hw_debug >> 8 & 3;
        ThiefLogAlways("debug: hardware renderer test mode %d", portal_hw_debug);
        return TRUE;
    }
    if (strcmp(command, "renderer") == 0)
        return UnportedRendererCommand(argument);
    if (strcmp(command, "fly") == 0) {
        s_bFly = atoi(argument) != 0;
        ThiefLogAlways("debug: %s", s_bFly ? "free camera" : "player");
        return TRUE;
    }
    return FALSE;
}

void PortDebugInit(void)
{
    sPortDebugCamera camera;
    int mission = PortDebugMission();

    ThiefAutotestSetGameCommands(GameCommand);
    if (config_get_raw("ppc_fly", NULL, 0)) {
        s_bFly = TRUE;
        ThiefLogAlways("debug: ppc_fly (free camera, no player)");
    }
    if (config_get_int("ppc_frame_ms", &s_nFrameMs) && s_nFrameMs > 0)
        ThiefLogAlways("debug: ppc_frame_ms %d", s_nFrameMs);
    if (mission > 0)
        ThiefLogAlways("debug: ppc_mission %d (no intro, menus, briefing)", mission);
    if (PortDebugStartLocation(&camera))
        ThiefLogAlways("debug: ppc_location %.2f,%.2f,%.2f,%.1f,%.1f,%.1f", camera.pos.x, camera.pos.y, camera.pos.z,
                       camera.heading, camera.pitch, camera.bank);
}
