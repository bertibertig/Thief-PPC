// Thief PPC: the world representation in memory (portal\wrdb.h,
// wrfunc.h, wrbsp.h): the portal cells of the mission, read from the WR
// chunk by wrloop.cpp (format: re/formats/wr.md). Member offsets as in
// Dromed.exe (32-bit pointers on both machines); every member is read
// field by field and swapped to host order on load.
#ifndef WRDB_H
#define WRDB_H

#include "lg.h"
#include "matrixs.h"
#include "wrobj.h"

// A cell boundary or BSP plane: normal·p + plane_constant >= 0 inside.
struct PortalPlane {
    mxs_vector normal;
    float plane_constant;
};

// 8 bytes per polygon; portals are the last num_portal_polys.
struct PortalPolygon {
    uchar flags;
    uchar num_vertices;
    uchar planeid;
    uchar clut_id;
    ushort destination;        // portals: the cell on the other side
    uchar motion_index;
    uchar padding;
};

// 0x30 bytes per drawn polygon: texture axes and anchor.
struct PortalPolyRender {
    mxs_vector tex_u;
    mxs_vector tex_v;
    ushort u_base;
    ushort v_base;
    uchar texture_id;          // +0x1C, index into the mission's TXLIST
    uchar texture_anchor;      // +0x1D, vertex of the polygon
    ushort cached_surface;     // +0x1E, zeroed on load
    float texture_mag;         // +0x20
    mxs_vector center;         // +0x24
};

// 0x14 bytes per drawn polygon: its lightmaps (1 + one per animated light
// bit, pitch × h bytes each).
struct PortalLightMap {
    short base_u;
    short base_v;
    ushort pitch;
    uchar h;
    uchar w;
    uchar *data;               // +0x08
    ulong *dynamic_light;      // +0x0C, zeroed on load
    ulong anim_light_bitmask;  // +0x10
};

// 0x54 bytes per cell.
struct PortalCell {
    uchar num_vertices;        // +0x00
    uchar num_polys;           // +0x01
    uchar num_render_polys;    // +0x02
    uchar num_portal_polys;    // +0x03
    uchar num_planes;          // +0x04
    uchar medium;              // +0x05
    uchar flags;               // +0x06
    uchar portal_vertex_list;  // +0x07, zeroed on load
    mxs_vector *vpool;         // +0x08
    PortalPolygon *poly_list;  // +0x0C
    PortalPolygon *portal_list; // +0x10, &poly_list[num_polys - num_portal_polys]
    PortalPolyRender *render_list; // +0x14
    uchar *vertex_list;        // +0x18, vertex indices of all polygons
    ulong field_1c;            // +0x1C, read from the file (re/formats/wr.md "open")
    ulong leaf;                // +0x20, BSP leaf of the cell (wrBspTreeRefCells)
    PortalPlane *plane_list;   // +0x24
    void *render_data;         // +0x28, zeroed on load
    void *refs;                // +0x2C, objects in the cell, zeroed on load
    ushort num_vlist;          // +0x30, entries of vertex_list
    uchar num_anim_lights;     // +0x32
    uchar motion_index;        // +0x33
    ulong changed_anim_light_bitmask; // +0x34, bits of anim_light_index_list whose light changed
    ushort *anim_light_index_list; // +0x38
    PortalLightMap *light_list; // +0x3C, one per render polygon
    ushort *light_indices;     // +0x40
    mxs_vector sphere_center;  // +0x44
    float sphere_radius;       // +0x50
};

// Room for the cells of a mission (the original's static wr_cell[] array;
// the largest Thief Gold mission has fewer than 3000 cells).
#define MAX_REGIONS 8192

// Medium motion (wrdb.h): how the texture of a medium boundary (a water
// surface) with this motion_index is drawn this frame; medmotn.cpp moves
// it. 21 bytes per entry in the CELL_MOTION chunk.
#define MAX_CELL_MOTION 256
#define MEDIUM_AXIS_X 0
#define MEDIUM_AXIS_Y 1
#define MEDIUM_AXIS_Z 2
struct PortalCellMotion {
    mxs_vector center;         // the texture's origin and centre of rotation
    ushort angle;              // mxs_ang, 65536 per turn
    int in_motion;             // FALSE: the polygon's own texture mapping
    uchar major_axis;          // the plane the texture is projected along
};
extern PortalCellMotion portal_cell_motion[MAX_CELL_MOTION];

extern PortalCell *wr_cell[MAX_REGIONS];
extern int wr_num_cells;


#define CELL_INVALID -1
// Cell flag of a traversal in progress (cleared when it is done).
#define CELL_TRAVERSED 4

// wrtype.h: locations made from a vector, with the cell (or hint) of
// another location as their hint.
#define HintFromLocation(loc) ((loc)->cell == CELL_INVALID ? (loc)->hint : (loc)->cell)
#define SetHintFromLocation(dest, src) ((dest)->hint = HintFromLocation(src), (dest)->cell = CELL_INVALID)
#define MakeHintedLocationFromVector(dest, v, src) ((dest)->vec = *(v), SetHintFromLocation(dest, src))
#define MakeLocationFromVector(a, b) ((a)->vec = *(b), (a)->cell = CELL_INVALID, (a)->hint = CELL_INVALID)
#define UpdateChangedLocation(loc) SetHintFromLocation(loc, loc)

// BSP node (wrbsp.h, 16 bytes): the first word holds the parent index in
// its low 24 bits and the flags in the top byte (byte +3 in memory on the
// x86): leaf, plane reversed. A leaf's inside_index is its cell.
#define WRBSP_INVALID 0xFFFFFF
#define WRBSP_LEAF 0x01
#define WRBSP_REVERSED 0x04

struct wrBspNode {
    ulong parent_index;
    PortalPlane *plane;
    ulong inside_index;
    ulong outside_index;
};

static inline uint wrBspFlags(const wrBspNode *node) { return (uint)(node->parent_index >> 24); }

extern wrBspNode *g_wrBspTree;
extern int g_wrBspTreeSize;

// The light tables (ReadWriteLight): 0x28-byte records, all floats.
struct mls_multi_light {
    mxs_vector loc;
    mxs_vector dir;
    float bright;
    float inner, outer;
    float radius;
};

#define MAX_STATIC_LIGHTS 0x300
#define MAX_DYNAMIC_LIGHTS 0x20

extern int num_light;
extern int num_dyn;
extern mls_multi_light light_data[MAX_STATIC_LIGHTS];
extern mls_multi_light light_this[MAX_DYNAMIC_LIGHTS];

// The 4-byte cell/light pairs of the animated lights (animlgt.cpp): the
// cell and the light's bit in the cell's anim_light_index_list. Room for
// 16384: miss7.mis has 8218, more than the 8192 of older Dark builds.
struct sAnimLightToCell {
    ushort cell;
    uchar pos_in_cell_palette;
    uchar filler;
};

#define MAX_ANIM_LIGHT_TO_CELL 0x4000

extern int g_iCurAnimLightToCell;
extern sAnimLightToCell g_aAnimLightToCell[MAX_ANIM_LIGHT_TO_CELL];

struct ITagFile;

// wrloop.cpp
void FreeWR(void);
// The WR chunk of an open mission (the static database message handler
// at Dromed.exe 0x0045DA90, load part): TRUE when the world rep was read.
int WrLoadFromTagFile(ITagFile *file);

// wrbsp.cpp
PortalPlane *AddExtraPlane(mxs_vector normal, float constant);
void ClearExtraPlanes(void);
void wrBspTreeRefCells(uint node);
void wrBspTreeDeallocate(void);
uint wrBspFindLeaf(int cell);

// wrfunc.cpp
int ComputeCellForLocation(Location *loc);
#define CellFromLoc(loc) ((loc)->cell != CELL_INVALID ? (int)(loc)->cell : ComputeCellForLocation(loc))
float PortalDistPointFromPlane(const PortalPlane *plane, const mxs_vector *point);
int PortalTestLocationInsidePlane(const PortalPlane *plane, const mxs_vector *point);
int portal_crosses_bbox(const PortalCell *c, const PortalPolygon *p, int voff, const mxs_vector *mn,
                        const mxs_vector *mx);
int PortalCellsInArea(int *cells, int max, const mxs_vector *bmin, const mxs_vector *bmax, Location *seed);
int PortalTestInCell(int cell, const mxs_vector *point);

// wrcast.cpp: does the segment from (in cell) reach to through portals?
int PortalRaycast(int cell, const mxs_vector *from, const mxs_vector *to);
// The physics' form: hit gets where the ray stopped, PortalRaycastCell its
// cell, PortalRaycastFindPolygon the wall it met (-1 when none).
int PortalRaycast(Location *start, Location *end, Location *hit, int useZeroEpsilon);
extern int PortalRaycastCell;
int PortalRaycastFindPolygon(void);
int PortalPointInPolygon(const mxs_vector *point, const PortalCell *cell, const PortalPolygon *poly,
                         int vertexOffset);

// bspsphr.cpp: the cells a sphere touches (a BSP walk), at most
// BSPSPHR_OUTPUT_LIMIT.
#define BSPSPHR_OUTPUT_LIMIT 1024
int portal_cells_intersecting_sphere(Location *loc, float radius, int *outputList);

#endif
