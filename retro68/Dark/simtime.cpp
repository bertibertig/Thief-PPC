// Thief PPC: src\sim\simtime.cpp (Dromed.exe module simtime.obj), the sim
// clock and its loop client ("Sim Time Client", priority 0x2000, so it
// runs before the other clients of a frame).
//
// Left out: show_sim_time (0x0044DF90, the status bar), the
// scale_player_speed command (SetPlayerSpeedScale 0x0044DF60; the
// player's speed scales are not reconstructed yet), the network manager
// the client looks up on entering a mode, and the SIM_TIME block's save.

#include "simtime.h"
#include "thief_trace.h"

#include <string.h>

#include "appagg.h"
#include "command.h"
#include "config.h"
#include "dbasemsg.h"
#include "loopapi.h"
#include "loopmsg.h"
#include "simman.h"
#include "simstate.h"
#include "tagfile.h"
#include "thief_platform.h"

DEFINE_LG_GUID(LOOPID_SimTime, 0x322);

// 0x006B16A0: 10..125 ms, real time.
static sSimTimingParams s_Params = { 10, 125, 1.0f };
// 0x007D33B0 the sim time, 0x007D33B4 the frame's, 0x007D33B8 the time
// the mission file was loaded at.
static ulong s_nTicks, s_dTicks, s_nFileTicks;

// Dromed.exe 0x0044DEA0
ulong GetSimTime(void)
{
    return s_nTicks;
}

// Dromed.exe 0x0044DEB0
ulong GetSimFrameTime(void)
{
    return s_dTicks;
}

// Dromed.exe 0x0044DEC0
ulong GetSimFileTime(void)
{
    return s_nFileTicks;
}

// Dromed.exe 0x0044DED0
void SetSimTime(ulong time)
{
    s_dTicks = 0;
    s_nTicks = time;
}

// Dromed.exe 0x0044DEF0
void SetSimTimePassing(int passing)
{
    SimStateSetFlags(kSimTimePasses, passing);
}

// Dromed.exe 0x0044DF00
int IsSimTimePassing(void)
{
    return SimStateCheckFlags(kSimTimePasses) == kSimTimePasses;
}

// Dromed.exe 0x0044DF20
void SetSimTimingParams(const sSimTimingParams *params)
{
    s_Params = *params;
}

// Dromed.exe 0x0044DF40
const sSimTimingParams *GetSimTimingParams(void)
{
    return &s_Params;
}

// Dromed.exe 0x0044DF50
void SetSimTimeScale(float scale)
{
    s_Params.scale = scale;
}

// Dromed.exe 0x0044E0C0 (time_passes)
static void TimePassesCommand(bool passing)
{
    SetSimTimePassing(passing);
}

// 0x006B16B0 (without show_sim_time and scale_player_speed, see above).
static Command s_SimTimeCommands[] = {
    { "time_passes", FUNC_BOOL, (void *)TimePassesCommand, "Set whether sim time is passing", HK_ALL },
    { "scale_sim_time", FUNC_FLOAT, (void *)SetSimTimeScale, "Scale the speed at which the sim runs", HK_ALL },
};

// Dromed.exe 0x0044E1F0: a frame's real time as sim time.
static ulong ClampFrameTime(ulong ms)
{
    if (ms < s_Params.min_frame_time)
        ms = s_Params.min_frame_time;
    if (s_Params.max_frame_time != (ulong)-1 && ms > s_Params.max_frame_time)
        ms = s_Params.max_frame_time;
    if (s_Params.scale > 0.0f)
        ms = (ulong)(ms * s_Params.scale);
    return ms;
}

// Dromed.exe 0x0044E250: the commands, and the timing from the config
// (force_frame_time sets both bounds).
static void SimTimeAppInit(void)
{
    sSimTimingParams params = *GetSimTimingParams();
    int value;
    float scale;

    COMMANDS(s_SimTimeCommands, HK_ALL);
    if (config_get_int("max_frame_time", &value))
        params.max_frame_time = (ulong)value;
    if (config_get_int("min_frame_time", &value))
        params.min_frame_time = (ulong)value;
    if (config_get_int("force_frame_time", &value)) {
        params.max_frame_time = (ulong)value;
        params.min_frame_time = (ulong)value;
    }
    if (config_get_float("scale_sim_time", &scale))
        params.scale = scale;
    SetSimTimingParams(&params);
}

static const TagFileTag kSimTimeTag = { "SIM_TIME" };
// 0x006B1710
static const TagVersion kSimTimeVersion = { 0, 1 };

// Dromed.exe 0x0044E380 (load side): the sim and frame time, two
// little-endian longs.
static void SimTimeLoad(ITagFile *file)
{
    TagVersion version = kSimTimeVersion;

    if (file->OpenBlock(&kSimTimeTag, &version) < 0)
        return;
    if (file->OpenMode() == kTagOpenRead) {
        s_nTicks = (ulong)TagFileReadLE32(file);
        s_dTicks = (ulong)TagFileReadLE32(file);
    }
    file->CloseBlock();
}

// Dromed.exe 0x0044E300: a reset stops the sim and the clock; a mission
// load or save reads (writes) the clock. Then the sim manager's own block.
static void SimTimeDatabaseMsg(const sDatabaseMsg *msg)
{
    ISimManager *simMan = AppGetObj(ISimManager);
    ulong kind = DB_MSG(msg->msg);

    if (kind == kDatabaseReset) {
        simMan->StopSim();
        SetSimTime(0);
        s_nFileTicks = 0;
    } else if ((kind == kDatabaseLoad || kind == kDatabaseSave) && (msg->msg & kDBMission)) {
        if (kind == kDatabaseLoad)
            SimTimeLoad(msg->file);
        s_nFileTicks = s_nTicks;
    }
    simMan->DatabaseMsg(msg->msg, msg->file);
    simMan->Release();
}

struct sSimTimeClientData {
    tLoopClientData data;
    int spew; // spew_sim_time
};

// Dromed.exe 0x0044E110
static eLoopMessageResult SimTimeReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    sSimTimeClientData *client = (sSimTimeClientData *)context;

    switch (message) {
    case kMsgBeginFrame:
        s_dTicks = IsSimTimePassing() ? ClampFrameTime(((const sLoopFrameInfo *)data)->dTicks) : 0;
        s_nTicks += s_dTicks;
        // Port: the autotest's "tick N" (thief_trace.h) waits for the Nth
        // frame in which sim time passes (the game mode's).
        if (IsSimTimePassing())
            ++g_nThiefLogicTick;
        break;
    case kMsgEnd:
        delete client;
        break;
    case kMsgEnterMode:
    case kMsgResumeMode:
        client->spew = config_get_raw("spew_sim_time", NULL, 0) != 0;
        break;
    case kMsgDatabase:
        SimTimeDatabaseMsg((const sDatabaseMsg *)data);
        break;
    case kMsgAppInit:
        SimTimeAppInit();
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x0044E0E0
static ILoopClient *SimTimeClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    sSimTimeClientData *client = new sSimTimeClientData;

    client->data = data;
    client->spew = FALSE;
    return CreateSimpleLoopClient(SimTimeReceiveMessage, client, desc);
}

// Dromed.exe 0x006B1718
const sLoopClientDesc SimTimeLoopClientDesc = {
    &LOOPID_SimTime,
    "Sim Time Client",
    0x2000,
    kMsgEnd | kMsgsMode | kMsgBeginFrame | kMsgNormalFrame | kMsgPauseFrame | kMsgEndFrame | kMsgDatabase |
        kMsgAppInit | kMsgAppTerm,
    kLCF_Callback,
    { SimTimeClientFactory }
};
