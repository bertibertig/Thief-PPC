// Thief PPC: stand-in for loading a mission (Phase 3, m3.1; critical path
// step 1.9).
//
// The original loads a mission through the database (dbfile.cpp
// dbLoad/dbLoadTagFile 0x0040B170: the tag file opened by name through
// the datapath, then a load message to every database client: the world
// rep (wrloop.cpp), the textures (texsave.cpp), the object system,
// properties, links, ...). The world rep and the texture list are not
// database clients in the port yet; this stand-in opens the mission with
// the tag file library and hands it to their loaders. Then dbLoad loads
// the game system and the mission into the object system, the property
// and link managers (created by StandInCreateDatabase in
// Unported.cpp), and the renderer's objects and the player start come
// from the properties (UnportedObjProps.cpp). Then the test camera goes
// to the start, or to ppc_location (PortDebug.cpp).

#include "UnportedMission.h"

#include <stdio.h>
#include <string.h>

#include "appagg.h"
#include "cfgtool.h"
#include "dbfile.h"
#include "drkdiff.h"
#include "questapi.h"
#include "objmodel.h"
#include "PortDebug.h"
#include "portal.h"
#include "tagfile.h"
#include "texmem.h"
#include "litprop.h"
#include "UnportedObjProps.h"
#include "UnportedCreatures.h"
#include "motdb.h"
#include "phmod.h"
#include "wrdb.h"

// The player start: the PlayerFactory link's source object and its
// position. The camera is the player's eye: PLAYER_HEAD_POS (physapi.h,
// half the height 6 minus the radius 1.2) and the eye's 0.8 (phmoapi.cpp)
// above the object.
static int PlayerStart(sPortDebugCamera *camera)
{
    long obj;
    mxs_vector pos;
    ushort bank, pitch, heading;

    if (!StandInPlayerStart(&obj, &pos, &bank, &pitch, &heading))
        return FALSE;
    camera->pos = pos;
    camera->pos.z += PLAYER_HEAD_POS + PlayerGetEyeOffset().z;
    camera->bank = bank * 360.0f / 65536.0f;
    camera->pitch = pitch * 360.0f / 65536.0f;
    camera->heading = heading * 360.0f / 65536.0f;
    ThiefLogAlways("mission: player start is object %ld", obj);
    return TRUE;
}

int StandInLoadMission(int mission, int difficulty, cZipStorage *fam, cZipStorage *obj, cZipStorage *mesh,
                       cZipStorage *motions)
{
    IQuestData *quest;
    edbFiletype loaded;
    char name[16], path[256];
    ITagFile *file;
    DWORD start;
    sPortDebugCamera camera;
    int i, polys = 0, render = 0, portals = 0;

    sprintf(name, "miss%d.mis", mission);
    // dbLoad finds the file through the datapath of load_path.
    if (!find_file_in_config_path(path, name, "load_path"))
        strcpy(path, name);
    start = GetTickCount();
    file = TagFileOpen(path, kTagOpenRead);
    if (file == NULL) {
        ThiefLogAlways("mission: cannot open %s", path);
        return FALSE;
    }
    ThiefLogAlways("mission: %s opened in %lu ms", path, (unsigned long)(GetTickCount() - start));
    start = GetTickCount();
    if (!WrLoadFromTagFile(file)) {
        ThiefLogAlways("mission: no world rep in %s", path);
        file->Release();
        return FALSE;
    }
    for (i = 0; i < wr_num_cells; ++i) {
        polys += wr_cell[i]->num_polys;
        render += wr_cell[i]->num_render_polys;
        portals += wr_cell[i]->num_portal_polys;
    }
    ThiefLogAlways("mission: world rep %d cells, %d polygons (%d rendered, %d portals), %d BSP nodes in %lu ms",
                   wr_num_cells, polys, render, portals, g_wrBspTreeSize, (unsigned long)(GetTickCount() - start));
    // texture_Load (texsave.cpp 0x00459640), another database client.
    portal_flush_surfaces();
    TexmemLoadMission(file, fam);
    // The New Game screen's difficulty (drkmenu.cpp: a campaign quest
    // variable), then the database load: the game system (GAM_FILE,
    // dark.gam) and the mission through the object system, the property
    // and link managers, the file variables and the quest data. Then the
    // mission loop's kPrepMission state (drkmislp.cpp 0x00591440):
    // MISSION_COMPLETE goes, the level is prepared for the difficulty.
    start = GetTickCount();
    quest = AppGetObj(IQuestData);
    quest->Create("Difficulty", difficulty, kQuestDataCampaign);
    // The mission is open already (world rep, textures), and Mac OS does
    // not open it a second time: dbLoadTagFile with that file, as dbLoad
    // does after opening it.
    loaded = dbLoadTagFile(file, kFiletypeAll);
    ThiefLogAlways("mission: database load 0x%lx in %lu ms", (unsigned long)loaded,
                   (unsigned long)(GetTickCount() - start));
    quest->Delete("MISSION_COMPLETE");
    quest->Release();
    DarkPrepLevelForDifficulty();
    start = GetTickCount();
    StandInBuildObjects(file);
    AnimLightLoadMission();
    // MotionManagerLoad runs at startup in the original (motiondb.bin is
    // not part of the mission); the stand-in loads it with the mission.
    MotionManagerLoad(motions);
    StandInLoadCreatures(file);
    StandInAnimateCreatures(0);
    ThiefLogAlways("mission: objects read in %lu ms", (unsigned long)(GetTickCount() - start));
    start = GetTickCount();
    if (ObjModelInit(obj, mesh))
        rendobj_init_mission();
    ThiefLogAlways("mission: models loaded in %lu ms", (unsigned long)(GetTickCount() - start));
    if (PlayerStart(&camera))
        PortDebugSetCamera(&camera, "player start");
    else
        ThiefLogAlways("mission: no player start");
    file->Release();
    if (PortDebugStartLocation(&camera))
        PortDebugSetCamera(&camera, "ppc_location");
    return TRUE;
}
