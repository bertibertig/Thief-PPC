// Thief PPC: the software portal renderer's traversal (see portal.h).
//
// portal_render_scene (portal.c, Dromed.exe 0x0054B470) starts in the
// camera's cell with the whole screen as its clip region and explores
// front to back: select_next_region (0x0054AF10) picks an active cell no
// unexplored active cell points into (a topological sort, a cell's
// visible outgoing portals counted in its destinations); exploring it
// (explore_portals) projects each portal facing the camera
// (check_surface_visible 0x0054CB80: the camera on the inside of the
// portal's plane), clips it to the cell's region and hands the result to
// add_region (0x0054ACB0), which makes the destination active or unites
// the region with the one it has (PortalClipUnion 0x00553280; a cell
// already explored goes back to the unexplored ones). Then the cells are
// drawn in the reverse order (draw_region, portdraw.cpp). Regions are
// octagons as in portclip.c. Objects (rendobj.cpp) are drawn after the
// nearest of their cells. The lgd3d path is not reconstructed yet.
//
// Media: a cell reached through a portal with a clut_id (a medium
// boundary such as a water surface) adds the clut of the medium it is
// left through (its exit clut, else its motion or medium haze plus
// compute_water_clut) and the entry clut of the new medium to the chain
// it inherits (ClutChain, pt_clut.h); draw_region adds the cell's own
// haze. Only the first way into a cell counts (the original's "TODO: we
// should merge the clut info"). The distance through the medium
// (ZWATER, compute_portal_z) is not kept: compute_water_clut ignores
// it in 1.37.

#include "portal_.h"

#include <math.h>
#include <string.h>

#include "lgd3d.h"
#include "porthw.h"
#include "pt_clut.h"
#include "texmem.h"

mxs_vector portal_camera_loc;
float portal_cx, portal_cy, portal_focal;
int portal_width = 640, portal_height = 480;
ushort *portal_screen;
int portal_screen_row;
int portal_rgb555;
sPortalStats portal_stats;
ulong portal_frame;

// portal.c
uchar pt_medium_entry_clut[256];
uchar pt_medium_exit_clut[256];
uchar pt_medium_haze_clut[256];
uchar pt_motion_haze_clut[256];

static mxs_vector s_Right, s_Down, s_Forward;

#define MAX_ACTIVE 2048
#define MAX_OUTGOING (MAX_ACTIVE * 8)

struct sCellState {
    ulong frame;            // portal_frame when active
    uchar visited;          // explored (on the sorted part of the list)
    short incoming;         // active unexplored cells pointing here
    int outgoing;           // first entry in s_aOutgoing
    int numOutgoing;
    sPortalClip clip;
    sPortalPoint *points;   // the cell's vertices in camera space
    int order;              // place in s_aActive once sorted
    ClutChain clut;         // the cluts between the camera and the cell
};

static sCellState s_aState[MAX_REGIONS];
static int s_aActive[MAX_ACTIVE];
static int s_nActive, s_nSorted;
static ushort s_aOutgoing[MAX_OUTGOING];
static int s_nOutgoing;

// The objects to draw after each sorted cell, far to near.
#define MAX_OBJECTS 1024
static int s_aObjHead[MAX_ACTIVE];
static int s_aObjNext[MAX_OBJECTS];
static float s_aObjDist[MAX_OBJECTS];
static sPortalClip s_aObjClip[MAX_OBJECTS];

// The camera space vertices of the frame's cells.
#define POINT_POOL 65536
static sPortalPoint s_aPointPool[POINT_POOL];
static int s_nPoints;

void portal_dir_to_camera(const mxs_vector *v, mxs_vector *c)
{
    c->x = v->x * s_Right.x + v->y * s_Right.y + v->z * s_Right.z;
    c->y = v->x * s_Down.x + v->y * s_Down.y + v->z * s_Down.z;
    c->z = v->x * s_Forward.x + v->y * s_Forward.y + v->z * s_Forward.z;
}

void portal_to_camera(const mxs_vector *world, sPortalPoint *point)
{
    mxs_vector d, c;

    d.x = world->x - portal_camera_loc.x;
    d.y = world->y - portal_camera_loc.y;
    d.z = world->z - portal_camera_loc.z;
    portal_dir_to_camera(&d, &c);
    point->x = c.x;
    point->y = c.y;
    point->z = c.z;
}

static void SetupCamera(const sPortalCamera *camera)
{
    const float toRad = 3.14159265f / 180.0f;
    float ch = (float)cos(camera->heading * toRad), sh = (float)sin(camera->heading * toRad);
    float cp = (float)cos(camera->pitch * toRad), sp = (float)sin(camera->pitch * toRad);
    float cb = (float)cos(camera->bank * toRad), sb = (float)sin(camera->bank * toRad);
    mxs_vector up, right;

    portal_camera_loc = camera->pos;
    // Heading about z (0 = +x, 90 = +y), pitch down, bank about forward.
    s_Forward.x = ch * cp;
    s_Forward.y = sh * cp;
    s_Forward.z = -sp;
    up.x = ch * sp;
    up.y = sh * sp;
    up.z = cp;
    right.x = sh;
    right.y = -ch;
    right.z = 0;
    s_Right.x = right.x * cb + up.x * sb;
    s_Right.y = right.y * cb + up.y * sb;
    s_Right.z = right.z * cb + up.z * sb;
    s_Down.x = -(up.x * cb - right.x * sb);
    s_Down.y = -(up.y * cb - right.y * sb);
    s_Down.z = -(up.z * cb - right.z * sb);
    portal_cx = portal_width * 0.5f;
    portal_cy = portal_height * 0.5f;
    // Zoom 1: 90 degrees across the screen's width.
    portal_focal = portal_width * 0.5f;
}

// setup_cell: the cell's vertices into camera space.
static int SetupCell(int cell)
{
    PortalCell *r = wr_cell[cell];
    sPortalPoint *p;
    int i;

    if (s_nPoints + r->num_vertices > POINT_POOL)
        return FALSE;
    p = s_aState[cell].points = &s_aPointPool[s_nPoints];
    s_nPoints += r->num_vertices;
    for (i = 0; i < r->num_vertices; ++i)
        portal_to_camera(&r->vpool[i], &p[i]);
    return TRUE;
}

static int Active(int cell)
{
    return s_aState[cell].frame == portal_frame;
}

static int HasPortalTo(int from, int to)
{
    const sCellState *s = &s_aState[from];
    int i;

    if (!Active(from))
        return FALSE;
    for (i = 0; i < s->numOutgoing; ++i)
        if (s_aOutgoing[s->outgoing + i] == to)
            return TRUE;
    return FALSE;
}

static int PortalFacing(PortalCell *r, PortalPolygon *p)
{
    return PortalDistPointFromPlane(&r->plane_list[p->planeid], &portal_camera_loc) > 0;
}

// examine_portals (0x0054A9D0) and mark_outgoing_portals: the visible
// portals' destinations, counted as entries into them.
static void ExaminePortals(int cell)
{
    PortalCell *r = wr_cell[cell];
    sCellState *s = &s_aState[cell];
    PortalPolygon *p = r->portal_list;
    int n = r->num_portal_polys;

    s->outgoing = s_nOutgoing;
    s->numOutgoing = 0;
    for (; n--; ++p) {
        if (HasPortalTo(p->destination, cell))
            continue;
        if (PortalFacing(r, p) && s_nOutgoing < MAX_OUTGOING) {
            s_aOutgoing[s_nOutgoing++] = p->destination;
            ++s->numOutgoing;
        }
    }
}

static void MarkOutgoing(int cell, int delta)
{
    sCellState *s = &s_aState[cell];
    int i;

    for (i = 0; i < s->numOutgoing; ++i) {
        int to = s_aOutgoing[s->outgoing + i];

        if (Active(to))
            s_aState[to].incoming = (short)(s_aState[to].incoming + delta);
    }
}

static void ClipUnion(sPortalClip *a, const sPortalClip *b)
{
    int i;

    for (i = 0; i < 4; ++i) {
        if (b->lo[i] < a->lo[i])
            a->lo[i] = b->lo[i];
        if (b->hi[i] > a->hi[i])
            a->hi[i] = b->hi[i];
    }
}

// A medium boundary between cells from and to: the exit (or haze) clut
// of from's medium and the entry clut of to's; with both, the entry clut
// is applied first.
static void AddMediumClut(sCellState *s, const PortalCell *from, const PortalCell *to, ClutChain *before)
{
    uchar clut = pt_medium_exit_clut[from->medium], clut2;

    if (!clut) {
        uchar haze = from->motion_index ? pt_motion_haze_clut[from->motion_index] : 0;

        if (!haze)
            haze = pt_medium_haze_clut[from->medium];
        if (haze)
            clut = (uchar)(haze + compute_water_clut());
    }
    clut2 = pt_medium_entry_clut[to->medium];
    if (clut2) {
        uchar first = clut2;

        clut2 = clut;
        clut = first;
    }
    if (clut) {
        s->clut.next = before->clut_id ? before : NULL;
        s->clut.clut_id = clut;
        s->clut.clut_id2 = clut2;
    }
}

// add_region: from cell src (-1 for the camera's cell) through portal p.
static void AddRegion(int cell, const sPortalClip *clip, int src, const PortalPolygon *p)
{
    sCellState *s = &s_aState[cell];
    int i, incoming;

    if (!Active(cell)) {
        if (s_nActive >= MAX_ACTIVE || !SetupCell(cell))
            return;
        s->frame = portal_frame;
        s->visited = FALSE;
        s->clip = *clip;
        s->clut.next = NULL;
        s->clut.clut_id = s->clut.clut_id2 = 0;
        if (src >= 0) {
            s->clut = s_aState[src].clut;
            if (p->clut_id)
                AddMediumClut(s, wr_cell[src], wr_cell[cell], &s_aState[src].clut);
        }
        // Entries from active cells that already point here.
        incoming = 0;
        for (i = s_nSorted; i < s_nActive; ++i)
            if (HasPortalTo(s_aActive[i], cell))
                ++incoming;
        s->incoming = (short)incoming;
        s_aActive[s_nActive++] = cell;
        ExaminePortals(cell);
        MarkOutgoing(cell, 1);
        return;
    }
    ClipUnion(&s->clip, clip);
    if (s->visited) {
        // Back to the unexplored part: explored again with the bigger
        // region, and sorted after what points into it.
        for (i = 0; s_aActive[i] != cell; ++i)
            ;
        memmove(&s_aActive[i], &s_aActive[i + 1], sizeof(s_aActive[0]) * (size_t)(s_nSorted - i - 1));
        s_aActive[--s_nSorted] = cell;
        s->visited = FALSE;
        MarkOutgoing(cell, 1);
    }
}

// select_next_region: an unexplored active cell nothing unexplored points
// into (the first one when there is a cycle); moved to the end of the
// sorted part.
static int SelectNextRegion(void)
{
    int i, best = s_nSorted, cell;

    for (i = s_nSorted; i < s_nActive; ++i)
        if (s_aState[s_aActive[i]].incoming <= 0) {
            best = i;
            break;
        }
    cell = s_aActive[best];
    s_aActive[best] = s_aActive[s_nSorted];
    s_aActive[s_nSorted++] = cell;
    s_aState[cell].visited = TRUE;
    MarkOutgoing(cell, -1);
    return cell;
}

static void Bounds(int n, const sPortalPoint *p, sPortalClip *c)
{
    int i;

    c->lo[0] = c->hi[0] = p[0].sx;
    c->lo[1] = c->hi[1] = p[0].sy;
    c->lo[2] = c->hi[2] = p[0].sx + p[0].sy;
    c->lo[3] = c->hi[3] = p[0].sx - p[0].sy;
    for (i = 1; i < n; ++i) {
        float v[4] = { p[i].sx, p[i].sy, p[i].sx + p[i].sy, p[i].sx - p[i].sy };
        int k;

        for (k = 0; k < 4; ++k) {
            if (v[k] < c->lo[k])
                c->lo[k] = v[k];
            if (v[k] > c->hi[k])
                c->hi[k] = v[k];
        }
    }
}

// explore_portals: each outgoing portal clipped to the cell's region.
static void ExplorePortals(int cell)
{
    PortalCell *r = wr_cell[cell];
    sCellState *s = &s_aState[cell];
    PortalPolygon *p;
    sPortalPoint in[PORTAL_MAX_VERTS], out[PORTAL_MAX_VERTS + 8];
    sPortalClip c;
    int i, k, n, voff = 0, first = r->num_polys - r->num_portal_polys;

    for (i = 0; i < first; ++i)
        voff += r->poly_list[i].num_vertices;
    for (p = r->portal_list, i = 0; i < r->num_portal_polys; voff += p->num_vertices, ++i, ++p) {
        if ((p->flags & PORTAL_BLOCKS_VISION_FLAG) || !PortalFacing(r, p))
            continue;
        if (p->num_vertices > PORTAL_MAX_VERTS)
            continue;
        for (k = 0; k < p->num_vertices; ++k)
            in[k] = s->points[r->vertex_list[voff + k]];
        n = portal_clip_near(p->num_vertices, in, out);
        if (n < 3) {
            // All of it at or behind the near plane while we face it:
            // the camera is in the portal; the destination gets our
            // whole region.
            int behind = 0;

            for (k = 0; k < p->num_vertices; ++k)
                if (in[k].z <= 0.0f)
                    ++behind;
            if (behind == p->num_vertices)
                continue;
            c = s->clip;
        } else {
            Bounds(n, out, &c);
            for (k = 0; k < 4; ++k) {
                if (s->clip.lo[k] > c.lo[k])
                    c.lo[k] = s->clip.lo[k];
                if (s->clip.hi[k] < c.hi[k])
                    c.hi[k] = s->clip.hi[k];
                if (c.lo[k] >= c.hi[k])
                    break;
            }
            if (k < 4)
                continue;
        }
        AddRegion(p->destination, &c, cell, p);
    }
}

// Each object goes after the nearest of its cells that this frame draws
// (the last drawn), clipped to the union of those cells' regions.
static void PlaceObjects(void)
{
    int i, k, n = rendobj_count();

    if (n > MAX_OBJECTS)
        n = MAX_OBJECTS;
    for (i = 0; i < s_nSorted; ++i) {
        s_aState[s_aActive[i]].order = i;
        s_aObjHead[i] = -1;
    }
    for (i = 0; i < n; ++i) {
        int count, best = -1, *link;
        const short *cells = rendobj_cells(i, &count);

        for (k = 0; k < count; ++k) {
            sCellState *s = &s_aState[cells[k]];

            if (s->frame != portal_frame || !s->visited)
                continue;
            if (best < 0) {
                s_aObjClip[i] = s->clip;
                best = s->order;
            } else {
                ClipUnion(&s_aObjClip[i], &s->clip);
                if (s->order < best)
                    best = s->order;
            }
        }
        if (best < 0)
            continue;
        s_aObjDist[i] = rendobj_distance2(i);
        for (link = &s_aObjHead[best]; *link >= 0 && s_aObjDist[*link] > s_aObjDist[i]; link = &s_aObjNext[*link])
            ;
        s_aObjNext[i] = *link;
        *link = i;
    }
}

void portal_render_scene(const sPortalCamera *camera, ushort *screen, int pitch, sPortalStats *stats)
{
    Location loc;
    sPortalClip all;
    int y, i, cell;

    ++portal_frame;
    portal_screen = screen;
    portal_screen_row = pitch / 2;
    memset(&portal_stats, 0, sizeof(portal_stats));
    portal_surface_frame();
    SetupCamera(camera);
    loc.vec = camera->pos;
    loc.cell = -1;
    loc.hint = -1;
    cell = ComputeCellForLocation(&loc);
    portal_stats.cell = cell;
    if (g_lgd3d) {
        porthw_start_frame((int)portal_frame);
        lgd3d_start_frame((int)portal_frame);
    }
    if (cell < 0) {
        if (g_lgd3d)
            lgd3d_end_frame();
        else
            for (y = 0; y < portal_height; ++y)
                memset(screen + y * portal_screen_row, 0, (size_t)portal_width * 2);
        if (stats)
            *stats = portal_stats;
        return;
    }
    if (!g_lgd3d)
        for (y = 0; y < portal_height; ++y)
            memset(screen + y * portal_screen_row, 0, (size_t)portal_width * 2);
    // The whole screen; pixel centres at +0.5.
    all.lo[0] = 0;
    all.hi[0] = (float)portal_width;
    all.lo[1] = 0;
    all.hi[1] = (float)portal_height;
    all.lo[2] = 0;
    all.hi[2] = (float)(portal_width + portal_height);
    all.lo[3] = (float)-portal_height;
    all.hi[3] = (float)portal_width;
    s_nActive = s_nSorted = s_nOutgoing = s_nPoints = 0;
    AddRegion(cell, &all, -1, NULL);
    while (s_nSorted < s_nActive)
        ExplorePortals(SelectNextRegion());
    PlaceObjects();
    if (g_lgd3d) {
        // The lightmaps in view into their textures, then the cells back
        // to front; the objects compare with the z the cells wrote.
        for (i = 0; i < s_nSorted; ++i)
            portal_preload_lightmaps(s_aActive[i]);
        porthw_end_frame();
        for (i = s_nSorted - 1; i >= 0; --i) {
            sCellState *s = &s_aState[s_aActive[i]];
            int o;

            draw_region_lgd3d(s_aActive[i], s->points, &s->clip);
            if (s_aObjHead[i] >= 0) {
                lgd3d_set_zcompare(!(portal_hw_debug & 4));
                for (o = s_aObjHead[i]; o >= 0; o = s_aObjNext[o])
                    rendobj_render(o, &s_aObjClip[o]);
                lgd3d_set_zcompare(FALSE);
            }
            portal_render_water_polys();
        }
        portal_render_water_overlay(cell);
        // Port: the picture for a screenshot.
        if (screen != NULL)
            lgd3d_read_frame(screen, pitch, portal_rgb555);
        lgd3d_end_frame();
        portal_stats.cells = s_nSorted;
        if (stats)
            *stats = portal_stats;
        return;
    }
    // Back to front, each cell's objects after its polygons.
    for (i = s_nSorted - 1; i >= 0; --i) {
        sCellState *s = &s_aState[s_aActive[i]];
        int o;

        draw_region(s_aActive[i], s->points, &s->clip, &s->clut);
        for (o = s_aObjHead[i]; o >= 0; o = s_aObjNext[o])
            rendobj_render(o, &s_aObjClip[o]);
    }
    portal_stats.cells = s_nSorted;
    if (stats)
        *stats = portal_stats;
}
