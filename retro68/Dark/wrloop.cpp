// Thief PPC: src\portal wrloop.cpp (Dromed.exe module wrloop.obj): loading
// and freeing the world representation, the WR chunk of a mission (format
// re/formats/wr.md).
//
// The original reads every structure through a callback (buffer, element
// size, count) that moves raw bytes from the tag file; the port reads the
// same members in the same order, field by field, swapping them to host
// order (ReadWriteNonPtrPortalCell already reads the cell header member by
// member in the original). Writing (WriteWR) is editor/save work and not
// here.
//
// Not reconstructed yet and left out: the CSG database (editor only, read
// after the light tables), the arena allocator for the world rep (its size
// is reset to 0 before every load in the original, so every block comes
// from operator new anyway), and the calls into systems that do not exist
// yet in FreeWR and the loader: clear_surface_cache, ObjDeleteAllRefs,
// reset_dynamic_lights, portal_cleanup_water_hack,
// family_clear_all, texture_Load (TXLIST) and the room/BRLIST loader
// 0x004066F0. The medium motion (CELL_MOTION) is read after the WR chunk,
// as the original's listener does.

#include <stdio.h>
#include <string.h>

#include "animlgt.h"
#include "medmotn.h"

#include "tagfile.h"
#include "wrdb.h"

PortalCell *wr_cell[MAX_REGIONS];
int wr_num_cells;

// Defined in mlight in the original; here
// until it is reconstructed.
int num_light;
int num_dyn;
mls_multi_light light_data[MAX_STATIC_LIGHTS];
mls_multi_light light_this[MAX_DYNAMIC_LIGHTS];

// The editor's "level needs portalizing/relighting" flags the loader sets.
int gedit_editted;
int gedcsg_level_valid;
int gedcsg_lighting_ok;
int wr_db_disabled;

static const TagFileTag kWrTag = { "WR" };
// 0x006B3990 (WrVersion) and 0x006B3998 (AcceptWrVersion): only 0.23.
static const VersionNum kWrVersion = { 0, 23 };
static const VersionNum kAcceptWrVersion = { 0, 23 };

// The file the read callback reads from (0x007D52B8).
static ITagFile *s_pWrFile;

static ulong ReadU32(void)
{
    return (ulong)TagFileReadLE32(s_pWrFile);
}

static ushort ReadU16(void)
{
    return (ushort)TagFileReadLE16(s_pWrFile);
}

static uchar ReadU8(void)
{
    uchar value = 0;

    s_pWrFile->Read((char *)&value, 1);
    return value;
}

static float ReadFloat(void)
{
    return TagFileReadFloat(s_pWrFile);
}

static void ReadVector(mxs_vector *vector)
{
    vector->x = ReadFloat();
    vector->y = ReadFloat();
    vector->z = ReadFloat();
}

static void ReadBytes(void *buffer, ulong size)
{
    s_pWrFile->Read((char *)buffer, (int)size);
}

static void ReadPlane(PortalPlane *plane)
{
    ReadVector(&plane->normal);
    plane->plane_constant = ReadFloat();
}

static void ReadLight(mls_multi_light *light)
{
    ReadVector(&light->loc);
    ReadVector(&light->dir);
    light->bright = ReadFloat();
    light->inner = ReadFloat();
    light->outer = ReadFloat();
    light->radius = ReadFloat();
}

// Dromed.exe 0x0045D770: the world rep's allocator (an arena when one is
// set up, operator new otherwise; see the file comment).
static void *WrAlloc(ulong size)
{
    return operator new(size);
}

// Dromed.exe 0x0045D230
static void WrFree(void *block)
{
    operator delete(block);
}

// Dromed.exe 0x0045D480: static lightmap plus one per animated light bit.
static int LightmapCount(const PortalCell *cell, int poly)
{
    ulong mask = cell->light_list[poly].anim_light_bitmask;
    int count = 1;

    for (; mask != 0; mask >>= 1)
        if (mask & 1)
            ++count;
    return count;
}

// Dromed.exe 0x0045CFE0: 31 bytes, member by member.
static ulong ReadWriteNonPtrPortalCell(PortalCell *cell)
{
    cell->num_vertices = ReadU8();
    cell->num_polys = ReadU8();
    cell->num_render_polys = ReadU8();
    cell->num_portal_polys = ReadU8();
    cell->num_planes = ReadU8();
    cell->medium = ReadU8();
    cell->flags = ReadU8();
    cell->field_1c = ReadU32();
    cell->num_vlist = ReadU16();
    cell->num_anim_lights = ReadU8();
    cell->motion_index = ReadU8();
    ReadVector(&cell->sphere_center);
    cell->sphere_radius = ReadFloat();
    return 0x1F;
}

// The extra planes and nodes of the BSP tree (wrbsp.cpp, through the read
// callback in the original).
void wrBspTreeRead(ulong (*readU32)(void), float (*readFloat)(void));

// Dromed.exe 0x0045D4B0
static void ReadWR(void)
{
    int i, j;

    wr_num_cells = (int)ReadU32();
    if (wr_num_cells > MAX_REGIONS) {
        CriticalMsg1(LogFmt("ReadWR: %d cells, room for %d", wr_num_cells, MAX_REGIONS));
        wr_num_cells = MAX_REGIONS;
    }
    gedcsg_lighting_ok = wr_num_cells > 0;
    gedit_editted = wr_num_cells < 1;
    gedcsg_level_valid = wr_num_cells > 0;
    for (i = 0; i < wr_num_cells; ++i) {
        PortalCell *cell = (PortalCell *)WrAlloc(sizeof(PortalCell));
        ulong count;

        wr_cell[i] = cell;
        ReadWriteNonPtrPortalCell(cell);

        cell->vpool = (mxs_vector *)WrAlloc(cell->num_vertices * sizeof(mxs_vector));
        for (j = 0; j < cell->num_vertices; ++j)
            ReadVector(&cell->vpool[j]);

        cell->poly_list = (PortalPolygon *)WrAlloc(cell->num_polys * sizeof(PortalPolygon));
        for (j = 0; j < cell->num_polys; ++j) {
            PortalPolygon *poly = &cell->poly_list[j];

            poly->flags = ReadU8();
            poly->num_vertices = ReadU8();
            poly->planeid = ReadU8();
            poly->clut_id = ReadU8();
            poly->destination = ReadU16();
            poly->motion_index = ReadU8();
            poly->padding = ReadU8();
        }

        cell->render_list = (PortalPolyRender *)WrAlloc(cell->num_render_polys * sizeof(PortalPolyRender));
        for (j = 0; j < cell->num_render_polys; ++j) {
            PortalPolyRender *render = &cell->render_list[j];

            ReadVector(&render->tex_u);
            ReadVector(&render->tex_v);
            render->u_base = ReadU16();
            render->v_base = ReadU16();
            render->texture_id = ReadU8();
            render->texture_anchor = ReadU8();
            render->cached_surface = ReadU16();
            render->texture_mag = ReadFloat();
            ReadVector(&render->center);
            render->cached_surface = 0;
        }
        cell->portal_list = cell->poly_list + (cell->num_polys - cell->num_portal_polys);

        count = ReadU32();
        cell->vertex_list = (uchar *)WrAlloc(count);
        ReadBytes(cell->vertex_list, count);

        cell->plane_list = (PortalPlane *)WrAlloc(cell->num_planes * sizeof(PortalPlane));
        for (j = 0; j < cell->num_planes; ++j)
            ReadPlane(&cell->plane_list[j]);

        if (cell->num_anim_lights == 0) {
            cell->anim_light_index_list = NULL;
        } else {
            cell->anim_light_index_list = (ushort *)WrAlloc(cell->num_anim_lights * sizeof(ushort));
            for (j = 0; j < cell->num_anim_lights; ++j)
                cell->anim_light_index_list[j] = ReadU16();
        }

        cell->light_list = (PortalLightMap *)WrAlloc(cell->num_render_polys * sizeof(PortalLightMap));
        for (j = 0; j < cell->num_render_polys; ++j) {
            PortalLightMap *map = &cell->light_list[j];

            map->base_u = (short)ReadU16();
            map->base_v = (short)ReadU16();
            map->pitch = ReadU16();
            map->h = ReadU8();
            map->w = ReadU8();
            ReadU32(); // data pointer
            ReadU32(); // dynamic light pointer
            map->anim_light_bitmask = ReadU32();
        }
        for (j = 0; j < cell->num_render_polys; ++j) {
            PortalLightMap *map = &cell->light_list[j];
            ulong size = (ulong)LightmapCount(cell, j) * map->h * (ulong)(long)(short)map->pitch;

            map->data = (uchar *)WrAlloc(size);
            ReadBytes(map->data, size);
            map->dynamic_light = NULL;
        }

        count = ReadU32();
        cell->light_indices = (ushort *)WrAlloc(count * sizeof(ushort));
        for (j = 0; j < (int)count; ++j)
            cell->light_indices[j] = ReadU16();

        cell->refs = NULL;
        cell->render_data = NULL;
        cell->changed_anim_light_bitmask = 0;
        cell->portal_vertex_list = 0;
    }
    wrBspTreeRead(ReadU32, ReadFloat);
    wrBspTreeRefCells(0);
}

// Dromed.exe 0x0045D820 (read direction).
static void ReadWriteLight(void)
{
    int i;

    num_light = (int)ReadU32();
    num_dyn = (int)ReadU32();
    for (i = 0; i < MAX_STATIC_LIGHTS; ++i)
        ReadLight(&light_data[i]);
    for (i = 0; i < MAX_DYNAMIC_LIGHTS; ++i)
        ReadLight(&light_this[i]);
    g_iCurAnimLightToCell = (int)ReadU32();
    if (g_iCurAnimLightToCell > MAX_ANIM_LIGHT_TO_CELL) {
        CriticalMsg1(LogFmt("ReadWriteLight: %d light/cell pairs", g_iCurAnimLightToCell));
        g_iCurAnimLightToCell = MAX_ANIM_LIGHT_TO_CELL;
    }
    for (i = 0; i < g_iCurAnimLightToCell; ++i) {
        g_aAnimLightToCell[i].cell = ReadU16();
        g_aAnimLightToCell[i].pos_in_cell_palette = ReadU8();
        g_aAnimLightToCell[i].filler = ReadU8();
    }
}

// Dromed.exe 0x0045D0A0
void FreeWR(void)
{
    int i, j;

    AnimLightClear();
    for (i = 0; i < wr_num_cells; ++i) {
        PortalCell *cell = wr_cell[i];

        if (cell == NULL)
            continue;
        if (cell->vpool)
            WrFree(cell->vpool);
        if (cell->poly_list)
            WrFree(cell->poly_list);
        if (cell->render_list)
            WrFree(cell->render_list);
        if (cell->vertex_list)
            WrFree(cell->vertex_list);
        if (cell->plane_list)
            WrFree(cell->plane_list);
        if (cell->render_data)
            WrFree(cell->render_data);
        if (cell->anim_light_index_list)
            WrFree(cell->anim_light_index_list);
        if (cell->light_list) {
            for (j = 0; j < cell->num_render_polys; ++j) {
                if (cell->light_list[j].data)
                    WrFree(cell->light_list[j].data);
                if (cell->light_list[j].dynamic_light)
                    WrFree(cell->light_list[j].dynamic_light);
            }
            WrFree(cell->light_list);
        }
        if (cell->light_indices)
            WrFree(cell->light_indices);
        WrFree(cell);
        wr_cell[i] = NULL;
    }
    wr_num_cells = 0;
}

// Dromed.exe 0x0045DA40: opens the block, refuses versions older than the
// accepted one.
static int OpenWrBlock(ITagFile *file, VersionNum *version)
{
    long result;

    s_pWrFile = file;
    result = file->OpenBlock(&kWrTag, version);
    if (result < 0)
        return FALSE;
    if (VersionNumsCompare(version, &kAcceptWrVersion) < 0) {
        file->CloseBlock();
        return FALSE;
    }
    return TRUE;
}

static const TagFileTag kCellMotionTag = { "CELL_MOTION" };
// 0x006B39B0 and 0x006B39B8: only 0.1.
static const VersionNum kCellMotionVersion = { 0, 1 };

// Dromed.exe 0x0045D9E0, on a database reset: every motion in motion
// around the origin, projected along z, standing still.
static void ResetCellMotion(void)
{
    int i;

    memset(g_aMedMoCellMotion, 0, sizeof(g_aMedMoCellMotion));
    memset(portal_cell_motion, 0, sizeof(portal_cell_motion));
    for (i = 0; i < MAX_CELL_MOTION; ++i) {
        portal_cell_motion[i].in_motion = TRUE;
        portal_cell_motion[i].major_axis = MEDIUM_AXIS_Z;
    }
}

// Dromed.exe 0x0045D930 (the world rep's listener after the WR chunk)
// and 0x0045D9B0: the CELL_MOTION chunk, portal_cell_motion (21 bytes
// each: centre, angle, in_motion, major_axis, 2 pad bytes), then
// g_aMedMoCellMotion (14 bytes each: centre and angle change per
// second).
static void ReadCellMotion(ITagFile *file)
{
    VersionNum version = kCellMotionVersion;
    int i;

    // 0x0045DA40: the block opens and is not older.
    if (file->OpenBlock(&kCellMotionTag, &version) < 0)
        return;
    if (VersionNumsCompare(&version, &kCellMotionVersion) < 0) {
        file->CloseBlock();
        return;
    }
    s_pWrFile = file;
    for (i = 0; i < MAX_CELL_MOTION; ++i) {
        PortalCellMotion *m = &portal_cell_motion[i];
        uchar pad[2];

        ReadVector(&m->center);
        m->angle = ReadU16();
        m->in_motion = (int)ReadU32();
        m->major_axis = ReadU8();
        ReadBytes(pad, 2);
    }
    for (i = 0; i < MAX_CELL_MOTION; ++i) {
        ReadVector(&g_aMedMoCellMotion[i].center_change);
        g_aMedMoCellMotion[i].angle_change = ReadU16();
    }
    file->CloseBlock();
}

// Dromed.exe 0x0045DA90, the load message (kDatabaseLoad with the mission
// part): the previous world rep is freed by the reset message first.
int WrLoadFromTagFile(ITagFile *file)
{
    VersionNum version = kWrVersion;

    if (wr_db_disabled)
        return FALSE;
    FreeWR();
    wrBspTreeDeallocate();
    ClearExtraPlanes();
    if (!OpenWrBlock(file, &version)) {
        gedit_editted = TRUE;
        gedcsg_level_valid = FALSE;
        gedcsg_lighting_ok = FALSE;
        return FALSE;
    }
    // The size word (minor >= 0x12; older blocks use BlockSize) sized the
    // arena, which the port does not use.
    if (version.minor < 0x12)
        file->BlockSize(&kWrTag);
    else
        ReadU32();
    ReadWR();
    ReadWriteLight();
    ThiefLog("wr: %d cells, %d BSP nodes, %d + %d lights, %d light/cell pairs; read %lu of %lu bytes (the rest is the "
             "editor's CSG database)", wr_num_cells, g_wrBspTreeSize, num_light, num_dyn, g_iCurAnimLightToCell,
             (unsigned long)file->Tell(), (unsigned long)file->BlockSize(&kWrTag));
    file->CloseBlock();
    ResetCellMotion();
    ReadCellMotion(file);
    return TRUE;
}
