// Thief PPC: test hooks of the port (see PortDebug.h). No original code.

#include "PortDebug.h"
#include "lgd3d.h"
#include "portal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "appagg.h"
#include "doorphys.h"
#include "doorprop.h"
#include "iobjsys.h"
#include "objpos.h"
#include "osmmsgs.h"
#include "phmod.h"
#include "phmsg.h"
#include "physapi.h"
#include "playrobj.h"
#include "room.h"
#include "rooms.h"
#include "scrptapi.h"
#include "thief_autotest.h"
#include "UnportedObjProps.h"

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

// "obj N": the object's position and its physics model's.
static void LogObject(ObjID obj)
{
    const Position *pos = ObjPosGet(obj);
    const sPhysObjModel *model = PhysModelsGet(obj);

    if (pos == NULL)
        ThiefLogAlways("obj %d: no position", obj);
    else
        ThiefLogAlways("obj %d: position %.2f %.2f %.2f  facing %d %d %d (bank pitch heading)", obj, pos->loc.vec.x,
                       pos->loc.vec.y, pos->loc.vec.z, pos->fac.tx, pos->fac.ty, pos->fac.tz);
    if (model != NULL)
        ThiefLogAlways("obj %d: model %.2f %.2f %.2f  facing %d %d %d  flags 0x%lX  edges %.2f %.2f %.2f", obj,
                       model->pos.loc.vec.x, model->pos.loc.vec.y, model->pos.loc.vec.z, model->pos.fac.tx,
                       model->pos.fac.ty, model->pos.fac.tz, model->flags, model->edgeLen.x, model->edgeLen.y,
                       model->edgeLen.z);
    if (model != NULL && (model->type[0] == kPMT_Sphere || model->type[0] == kPMT_Point)) {
        mxs_vector velocity;

        PhysGetObjVelocity(obj, &velocity);
        ThiefLogAlways("obj %d: %s, velocity %.2f %.2f %.2f, %d submodels, radius %.2f, mass %.2f, elasticity %.2f",
                       obj, model->awake ? "awake" : "asleep", velocity.x, velocity.y, velocity.z,
                       model->numSubModels, model->radius[0], model->mass, model->elasticity);
    }
    if (model != NULL && (model->flags & kPMF_Rope)) {
        int type = 0;

        ObjGetCollisionType(obj, &type);
        for (int i = 0; i < model->numSubModels; ++i)
            ThiefLogAlways("obj %d: rope point %d at %.2f %.2f %.2f", obj, i, model->subLoc[i].x,
                           model->subLoc[i].y, model->subLoc[i].z);
        ThiefLogAlways("obj %d: rope, collision type 0x%X, controls 0x%lX", obj, type, model->ctrlType);
    }
    if (IsDoor(obj)) {
        static const char *const kStatus[] = {"closed", "open", "closing", "opening", "halted"};
        const sDoorProp *door = GetDoorProperty(obj);
        int status = GetDoorStatus(obj);

        ThiefLogAlways("obj %d: %s door, %s, axis %d, closed %.2f open %.2f, speed %.2f", obj,
                       door->type == kDoorRot ? "rot" : "trans", status >= 0 && status <= 4 ? kStatus[status] : "?",
                       door->axis, door->closed, door->open, door->base_speed);
    }
    for (int i = 0; i < StandInObjectCount(); ++i) {
        const sStandInObject *o = StandInObject(i);

        if (o->obj == obj)
            ThiefLogAlways("obj %d: drawn %s at %.2f %.2f %.2f  facing %d %d %d  scale %.2f %.2f %.2f", obj, o->model,
                           o->pos.x, o->pos.y, o->pos.z, o->bank, o->pitch, o->heading, o->scale.x, o->scale.y,
                           o->scale.z);
    }
}

// "door N open|close|toggle": the door physics directly (doorphys.cpp
// DoorPhysActivate, as the Door script service does).
static int DoorCommand(const char *argument)
{
    ObjID obj = atoi(argument);
    const char *what = strchr(argument, ' ');
    int action = DOORPHYS_TOGGLE;

    if (what != NULL) {
        ++what;
        if (strcmp(what, "open") == 0)
            action = DOORPHYS_OPEN;
        else if (strcmp(what, "close") == 0)
            action = DOORPHYS_CLOSE;
    }
    if (!IsDoor(obj)) {
        ThiefLogAlways("door %d: not a door", obj);
        return TRUE;
    }
    int was = GetDoorStatus(obj);

    DoorPhysActivate(obj, action);
    ThiefLogAlways("door %d: %s, was status %d, now %d", obj,
                   action == DOORPHYS_OPEN ? "open" : action == DOORPHYS_CLOSE ? "close" : "toggle", was,
                   GetDoorStatus(obj));
    return TRUE;
}

// "frob N": the player frobs the object in the world (FrobWorldEnd to its
// scripts, as the frob system will send it: step 5).
static int FrobCommand(const char *argument)
{
    IScriptMan *scriptMan = AppGetObj(IScriptMan);
    sFrobMsg *msg = new sFrobMsg(atoi(argument), "FrobWorldEnd");
    cMultiParm reply;

    msg->from = gPlayerObj;
    msg->SrcObjId = gPlayerObj;
    msg->DstObjId = msg->to;
    msg->Frobber = gPlayerObj;
    ThiefLogAlways("frob %d: FrobWorldEnd from the player %d", (int)msg->to, (int)gPlayerObj);
    scriptMan->SendMessage(msg, &reply);
    msg->Release();
    SafeRelease(scriptMan);
    return TRUE;
}

// "push N X Y Z": the object's velocity (PhysSetVelocity, as the Physics
// script service's SetVelocity); its model wakes up.
static int PushCommand(const char *argument)
{
    ObjID obj = OBJ_NULL;
    mxs_vector v = { 0, 0, 0 };

    if (sscanf(argument, "%d %f %f %f", &obj, &v.x, &v.y, &v.z) < 4) {
        ThiefLogAlways("push: N X Y Z");
        return TRUE;
    }
    PhysSetVelocity(obj, &v);
    ThiefLogAlways("push %d: velocity %.2f %.2f %.2f, %s", obj, v.x, v.y, v.z,
                   PhysModelsGet(obj) != NULL && PhysModelsGet(obj)->awake ? "awake" : "not moving");
    return TRUE;
}

// "launch N X,Y,Z [POWER]": the object put there with its facing and
// launched along it (PhysLaunchObject; power 0: it drops).
static int LaunchCommand(const char *argument)
{
    ObjID obj = atoi(argument);
    const char *at = strchr(argument, ' ');
    const char *power = at != NULL ? strchr(at + 1, ' ') : NULL;
    sPortDebugCamera camera;
    sPhysObjModel *model = PhysModelsGet(obj);
    mxs_vector zero = { 0, 0, 0 };

    if (at == NULL || model == NULL || !PortDebugParseLocation(at + 1, &camera)) {
        ThiefLogAlways("launch %d: no model or no position (launch N X,Y,Z [POWER])", obj);
        return TRUE;
    }
    if (!PhysLaunchObject(obj, &camera.pos, &model->pos.fac, power != NULL ? (float)atof(power + 1) : 0.0f, &zero))
        ThiefLogAlways("launch %d: its model cannot move", obj);
    else
        ThiefLogAlways("launch %d: at %.2f %.2f %.2f, power %.2f", obj, camera.pos.x, camera.pos.y, camera.pos.z,
                       power != NULL ? (float)atof(power + 1) : 0.0f);
    return TRUE;
}

// "phys": the awake models.
static void LogPhysics(void)
{
    int i;

    ThiefLogAlways("phys: %d models awake, %d objects subscribed", PhysNumAwakeObjModels(), PhysNumSubscriptions());
    for (i = 0; i < g_nPhysObjModels; ++i) {
        const sPhysObjModel *m = &g_aPhysObjModels[i];

        if (m->awake)
            ThiefLogAlways("phys: obj %d at %.2f %.2f %.2f velocity %.2f %.2f %.2f", (int)m->obj, m->pos.loc.vec.x,
                           m->pos.loc.vec.y, m->pos.loc.vec.z, m->dyn->velocity.x, m->dyn->velocity.y,
                           m->dyn->velocity.z);
    }
}

// "climb": the player's climb and mantle state.
static void PortDebugLogClimb(void)
{
    const sPhysModel *model = g_pPlayerModel;

    if (model == NULL) {
        ThiefLogAlways("climb: no player model");
        return;
    }
    ThiefLogAlways("climb: obj %d segment %d pct %.2f, mantle state %d target %.2f %.2f %.2f, mode %d, at %.2f %.2f "
                   "%.2f velocity %.2f %.2f %.2f",
                   (int)model->climbingObj, model->ropeSegment, model->ropePct, model->mantlingState,
                   model->mantlingTarget.x, model->mantlingTarget.y, model->mantlingTarget.z, (int)GetPlayerMode(),
                   model->pos.loc.vec.x, model->pos.loc.vec.y, model->pos.loc.vec.z, model->velocity.x,
                   model->velocity.y, model->velocity.z);
}

static int GameCommand(const char *command, const char *argument)
{
    sPortDebugCamera camera;

    if (strcmp(command, "door") == 0)
        return DoorCommand(argument);
    if (strcmp(command, "frob") == 0)
        return FrobCommand(argument);

    if (strcmp(command, "obj") == 0) {
        LogObject(atoi(argument));
        return TRUE;
    }
    if (strcmp(command, "push") == 0)
        return PushCommand(argument);
    if (strcmp(command, "launch") == 0)
        return LaunchCommand(argument);
    if (strcmp(command, "phystrace") == 0) {
        PhysTraceObj(atoi(argument));
        ThiefLogAlways("phystrace: obj %d", atoi(argument));
        return TRUE;
    }
    if (strcmp(command, "phys") == 0) {
        LogPhysics();
        return TRUE;
    }
    if (strcmp(command, "physlist") == 0) {
        // Every OBB of the mission: centre, size and climbable sides.
        for (int i = 0; i < g_nPhysObjModels; ++i) {
            const sPhysObjModel *m = &g_aPhysObjModels[i];

            if (m->type[0] == kPMT_OBB)
                ThiefLogAlways("physlist: obj %d OBB at %.2f %.2f %.2f heading %d edges %.2f %.2f %.2f climbable 0x%X",
                               (int)m->obj, m->pos.loc.vec.x + m->obbOffset.x, m->pos.loc.vec.y + m->obbOffset.y,
                               m->pos.loc.vec.z + m->obbOffset.z, m->pos.fac.tz, m->edgeLen.x, m->edgeLen.y,
                               m->edgeLen.z, m->climbableSides);
        }
        return TRUE;
    }
    if (strcmp(command, "climb") == 0) {
        PortDebugLogClimb();
        return TRUE;
    }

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
