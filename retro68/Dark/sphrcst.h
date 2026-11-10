// Thief PPC: the spherecaster (src\render\sphrcst.h, sphrcsts.h,
// sphrcstt.h): a sphere moved along a segment against the world rep's
// polygons, edges and vertices.
#ifndef SPHRCST_H
#define SPHRCST_H

#include "wrdb.h"

enum sSphrContactKind {
    kSphrPolygon,
    kSphrEdge,
    kSphrVertex
};

// One per polygon a contact touches (two for an edge, any number for a
// vertex in the original; the port records the one the cast found).
#define NO_NEXT_CONTACT_DATA -1
struct sSphrContactData {
    ushort cell_index;
    ushort polygon_index;
    ushort vertex_offset;      // the polygon's first entry in vertex_list
    uchar vertex_in_poly;      // edges: the start vertex, vertices: the vertex
    signed char next;
};

struct sSphrContact {
    sSphrContactKind kind;
    int first_contact_data;    // index into gaSphrContactData
    mxs_vector point_in_world; // where the sphere touches
    mxs_vector point_on_ray;   // the sphere's centre then
    float time;                // 0..1 along the cast
};

#define SPHR_MAX_CONTACT 16
extern sSphrContact gaSphrContact[SPHR_MAX_CONTACT];
extern int gSphrContactCount;

#define SPHR_MAX_CONTACT_DATA (SPHR_MAX_CONTACT * 2)
extern sSphrContactData gaSphrContactData[SPHR_MAX_CONTACT_DATA];
extern int gSphrContactDataCount;

#define SPHR_MAX_CELLS_REACHED BSPSPHR_OUTPUT_LIMIT
extern int gaSphrCellsReached[SPHR_MAX_CELLS_REACHED];
extern int gSphrCellCount;

// The earliest contacts of a sphere of the radius moved from start to end
// (all within the time epsilon of the first); flags: the portal flags
// that count as solid. Returns the number of contacts.
int SphrSpherecast(Location *startLoc, Location *endLoc, float sphereRadius, uchar flags, int *cellOutput,
                   int *cellOutputCount);
// The same with the reached cells in gaSphrCellsReached.
int SphrSpherecastStatic(Location *startLoc, Location *endLoc, float sphereRadius, uchar flags);
// FALSE when the sphere intersects any solid polygon.
int SphrSphereInWorld(Location *center, float radius, uchar portalFlags);

#endif
