// Thief PPC: stand-in for loading a mission (Phase 3, m3.1).
//
// The original loads a mission through the database (dbfile.cpp
// dbLoad/dbLoadTagFile 0x0040B170: the tag file opened by name through
// the datapath, then a load message to every database client: the world
// rep (wrloop.cpp), the textures (texsave.cpp), the object system,
// properties, links, ...). Of those clients the world rep and the texture
// list are reconstructed; the objects the renderer draws come from the
// object stand-in (UnportedObjects.cpp). This stand-in opens the
// mission with the reconstructed tag file library, hands it to the world
// rep loader and reads the player start the way the object system would
// find it: the PlayerFactory link's source (L$PlayerFac) and its position
// property (P$Position, re/formats/tagfile.md). Then the test camera goes
// to the start, or to ppc_location (PortDebug.cpp).

#include "UnportedMission.h"

#include <stdio.h>
#include <string.h>

#include "cfgtool.h"
#include "objmodel.h"
#include "PortDebug.h"
#include "portal.h"
#include "tagfile.h"
#include "texmem.h"
#include "litprop.h"
#include "UnportedObjects.h"
#include "UnportedCreatures.h"
#include "motdb.h"
#include "phmod.h"
#include "wrdb.h"

// The player start: the PlayerFactory link's source object and its
// position (obj s32, size u32, then position 3 f32, cell s16, hint s16,
// bank, pitch, heading u16).
static int ReadPlayerStart(ITagFile *file, sPortDebugCamera *camera)
{
    static const TagFileTag linkTag = { "L$PlayerFac" }, posTag = { "P$Position" };
    VersionNum version = { 0x7FFF, 0 };
    long source, obj, size;

    if (file->OpenBlock(&linkTag, &version) != 0)
        return FALSE;
    TagFileReadLE32(file); // link id
    source = TagFileReadLE32(file);
    file->CloseBlock();
    version.major = 0x7FFF;
    if (file->OpenBlock(&posTag, &version) != 0)
        return FALSE;
    while (file->TellFromEnd() >= 8) {
        obj = TagFileReadLE32(file);
        size = TagFileReadLE32(file);
        if (obj == source && size >= 22) {
            camera->pos.x = TagFileReadFloat(file);
            camera->pos.y = TagFileReadFloat(file);
            // The camera is the player's eye: PLAYER_HEAD_POS (physapi.h,
            // half the height 6 minus the radius 1.2) and the eye's 0.8
            // (phmoapi.cpp) above the object.
            camera->pos.z = TagFileReadFloat(file) + PLAYER_HEAD_POS + PlayerGetEyeOffset().z;
            TagFileReadLE32(file); // cell, hint
            camera->bank = (ushort)TagFileReadLE16(file) * 360.0f / 65536.0f;
            camera->pitch = (ushort)TagFileReadLE16(file) * 360.0f / 65536.0f;
            camera->heading = (ushort)TagFileReadLE16(file) * 360.0f / 65536.0f;
            file->CloseBlock();
            ThiefLogAlways("mission: player start is object %ld", source);
            return TRUE;
        }
        file->Seek((ulong)size, kTagSeekFromHere);
    }
    file->CloseBlock();
    return FALSE;
}

// The mission's game system: GAM_FILE (256 chars, "dark.gam"), opened
// through the datapath like the mission; NULL when missing.
static ITagFile *OpenGameSys(ITagFile *file)
{
    static const TagFileTag tag = { "GAM_FILE" };
    VersionNum version = { 0x7FFF, 0 };
    char name[257], path[256];

    strcpy(name, "dark.gam");
    if (file->OpenBlock(&tag, &version) == 0) {
        memset(name, 0, sizeof(name));
        file->Read(name, 256);
        file->CloseBlock();
    }
    if (!find_file_in_config_path(path, name, "load_path"))
        strcpy(path, name);
    return TagFileOpen(path, kTagOpenRead);
}

int StandInLoadMission(int mission, cZipStorage *fam, cZipStorage *obj, cZipStorage *mesh, cZipStorage *motions)
{
    ITagFile *gam;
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
    // The object system's clients: the game system's archetypes, then the
    // mission's objects; the models from obj.crf.
    start = GetTickCount();
    gam = OpenGameSys(file);
    if (gam == NULL)
        ThiefLogAlways("mission: no game system");
    StandInLoadObjects(gam, file);
    AnimLightLoadMission();
    // MotionManagerLoad runs at startup in the original (motiondb.bin is
    // not part of the mission); the stand-in loads it with the mission.
    MotionManagerLoad(motions);
    StandInLoadCreatures(file);
    StandInAnimateCreatures(0);
    if (gam)
        gam->Release();
    ThiefLogAlways("mission: objects read in %lu ms", (unsigned long)(GetTickCount() - start));
    start = GetTickCount();
    if (ObjModelInit(obj, mesh))
        rendobj_init_mission();
    ThiefLogAlways("mission: models loaded in %lu ms", (unsigned long)(GetTickCount() - start));
    if (ReadPlayerStart(file, &camera))
        PortDebugSetCamera(&camera, "player start");
    else
        ThiefLogAlways("mission: no player start");
    file->Release();
    if (PortDebugStartLocation(&camera))
        PortDebugSetCamera(&camera, "ppc_location");
    return TRUE;
}
