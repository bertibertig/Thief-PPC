// Thief PPC: src\render\sphrcst.cpp (Dromed.exe module sphrcst.obj), the
// spherecaster the physics moves its spheres with.
//
// The cast gathers the cells around it (bspsphr.cpp, more through portals
// it crosses) and tests, per cell and per plane that holds solid
// polygons, first the polygons at the point where the sphere meets the
// plane, then the polygons' edges (closest approach of the cast's line
// and the edge), then their vertices (inside the cast's cigar). Every hit
// no later than the earliest so far is registered; at the end only those
// within the time epsilon of the earliest remain. The original then joins
// the contacts of an edge or vertex shared by polygons of several cells
// (FindMatchingEdge/Vertices); the port keeps the one polygon the test
// found, which is what the physics uses of an edge or vertex.

#include "sphrcst.h"

#include <math.h>
#include <string.h>

#define SPHR_EPSILON 0.001f
#define PARALLEL_EPSILON 0.0001
#define REALLY_JUST_AMAZINGLY_BIG 100000000.0
#define NO_CONTACT 1.0f

#define MAX_POINTS_PER_PLANE 256
#define MAX_PLANES_PER_CELL 256

#define VERTEX_TESTED (1 << 0)
#define VERTEX_PAST_MIN_X (1 << 1)
#define VERTEX_PAST_MAX_X (1 << 2)
#define VERTEX_PAST_MIN_Y (1 << 3)
#define VERTEX_PAST_MAX_Y (1 << 4)
#define VERTEX_PAST_MIN_Z (1 << 5)
#define VERTEX_PAST_MAX_Z (1 << 6)
#define VERTEX_BBOX (VERTEX_PAST_MIN_X | VERTEX_PAST_MAX_X | VERTEX_PAST_MIN_Y | VERTEX_PAST_MAX_Y | VERTEX_PAST_MIN_Z | VERTEX_PAST_MAX_Z)

sSphrContact gaSphrContact[SPHR_MAX_CONTACT];
sSphrContactData gaSphrContactData[SPHR_MAX_CONTACT_DATA];
int gSphrContactCount;
int gSphrContactDataCount;
int gaSphrCellsReached[SPHR_MAX_CELLS_REACHED];
int gSphrCellCount;

struct sDVec {
    double x, y, z;
};

// The cast (set by SphrSpherecast).
static double s_dEpsilon;          // time epsilon: SPHR_EPSILON / length
static float s_fEarliestTime;
static mxs_vector s_StartPoint, s_EndPoint;
static sDVec s_dStartPoint;
static mxs_vector s_CastMin, s_CastMax;
static uchar s_aVertexFlags[MAX_POINTS_PER_PLANE];
static int s_aContactValid[SPHR_MAX_CONTACT];
static mxs_vector s_CastVector, s_CastUnitDirection;
static sDVec s_dCastUnitDirection;
static float s_fBasePlaneConstant;  // plane through the start, normal along the cast
static float s_fRadius, s_fRadiusSquared;  // with the epsilon
static float s_fCastLength;
static uchar s_PortalFlags;

static inline float Dot(const mxs_vector *a, const mxs_vector *b)
{
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

static inline float Dist2(const mxs_vector *a, const mxs_vector *b)
{
    float x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;

    return x * x + y * y + z * z;
}

static inline double DDot(const sDVec *a, const sDVec *b)
{
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

static inline void DCross(sDVec *out, const sDVec *a, const sDVec *b)
{
    out->x = a->y * b->z - a->z * b->y;
    out->y = a->z * b->x - a->x * b->z;
    out->z = a->x * b->y - a->y * b->x;
}

static inline double DNorm(sDVec *out, const sDVec *v)
{
    double len = sqrt(DDot(v, v));

    if (len > 0) {
        out->x = v->x / len;
        out->y = v->y / len;
        out->z = v->z / len;
    } else
        out->x = out->y = out->z = 0;
    return len;
}

static inline void ToD(sDVec *out, const mxs_vector *v)
{
    out->x = v->x;
    out->y = v->y;
    out->z = v->z;
}

// Does the sphere touch the polygon? (SphrSphereInWorld)
static int PolygonIntersectsSphere(const PortalCell *cell, const PortalPolygon *polygon, int vertexOffset,
                                   const mxs_vector *center, float radius)
{
    const PortalPlane *plane = &cell->plane_list[polygon->planeid];
    const uchar *vertexList = cell->vertex_list + vertexOffset;
    int numVertices = polygon->num_vertices, i;
    float planeDistance = Dot(&plane->normal, center) + plane->plane_constant, radiusSquared;
    mxs_vector projection;
    const mxs_vector *startVertex, *endVertex;

    if (planeDistance < 0.0f || planeDistance > radius)
        return FALSE;
    projection.x = center->x - plane->normal.x * planeDistance;
    projection.y = center->y - plane->normal.y * planeDistance;
    projection.z = center->z - plane->normal.z * planeDistance;
    if (PortalPointInPolygon(&projection, cell, polygon, vertexOffset))
        return TRUE;
    radiusSquared = radius * radius;
    for (i = 0; i < numVertices; ++i) {
        if (Dist2(center, &cell->vpool[vertexList[i]]) <= radiusSquared)
            return TRUE;
    }
    startVertex = &cell->vpool[vertexList[numVertices - 1]];
    for (i = 0; i < numVertices; ++i) {
        mxs_vector edge, toCenter;
        float edgeLength, along;

        endVertex = &cell->vpool[vertexList[i]];
        toCenter.x = center->x - startVertex->x;
        toCenter.y = center->y - startVertex->y;
        toCenter.z = center->z - startVertex->z;
        edge.x = endVertex->x - startVertex->x;
        edge.y = endVertex->y - startVertex->y;
        edge.z = endVertex->z - startVertex->z;
        edgeLength = sqrtf(Dot(&edge, &edge));
        if (edgeLength > 0) {
            along = Dot(&edge, &toCenter) / edgeLength;
            if (along >= 0.0f && along * along <= edgeLength * edgeLength &&
                Dist2(center, startVertex) - along * along < radiusSquared)
                return TRUE;
        }
        startVertex = endVertex;
    }
    return FALSE;
}

// A cell reached through a portal, unless it is listed already or later
// than the earliest contact.
static void AddCellToList(int cellIndex, float time, int *cellOutput, int *cellOutputCount)
{
    PortalCell *cell;

    if (*cellOutputCount == SPHR_MAX_CELLS_REACHED || cellIndex < 0 || cellIndex >= wr_num_cells)
        return;
    cell = wr_cell[cellIndex];
    if ((cell->flags & CELL_TRAVERSED) || time > s_fEarliestTime + s_dEpsilon)
        return;
    cell->flags |= CELL_TRAVERSED;
    cellOutput[(*cellOutputCount)++] = cellIndex;
}

static void SetRayBoundingBox(void)
{
    const float *s = &s_StartPoint.x, *e = &s_EndPoint.x;
    float *mn = &s_CastMin.x, *mx = &s_CastMax.x;
    int i;

    for (i = 0; i < 3; ++i) {
        if (s[i] > e[i]) {
            mx[i] = s[i] + s_fRadius;
            mn[i] = e[i] - s_fRadius;
        } else {
            mx[i] = e[i] + s_fRadius;
            mn[i] = s[i] - s_fRadius;
        }
    }
}

// Once per cell: how the vertices lie to the cast's bounding box.
static void SetVertexBoundingBoxes(const PortalCell *cell)
{
    int i;

    memset(s_aVertexFlags, 0, cell->num_vertices);
    for (i = 0; i < cell->num_vertices; ++i) {
        const mxs_vector *v = &cell->vpool[i];

        if (v->x < s_CastMin.x)
            s_aVertexFlags[i] |= VERTEX_PAST_MIN_X;
        else if (v->x > s_CastMax.x)
            s_aVertexFlags[i] |= VERTEX_PAST_MAX_X;
        if (v->y < s_CastMin.y)
            s_aVertexFlags[i] |= VERTEX_PAST_MIN_Y;
        else if (v->y > s_CastMax.y)
            s_aVertexFlags[i] |= VERTEX_PAST_MAX_Y;
        if (v->z < s_CastMin.z)
            s_aVertexFlags[i] |= VERTEX_PAST_MIN_Z;
        else if (v->z > s_CastMax.z)
            s_aVertexFlags[i] |= VERTEX_PAST_MAX_Z;
    }
}

static int RegisterContact(sSphrContactKind kind, const mxs_vector *pointInWorld, const mxs_vector *pointOnRay,
                           int cellIndex, int polygonIndex, int vertexOffset, int vertexInPoly, float time)
{
    sSphrContact *contact;
    sSphrContactData *data;

    if (gSphrContactCount == SPHR_MAX_CONTACT || gSphrContactDataCount == SPHR_MAX_CONTACT_DATA)
        return FALSE;
    if (time > s_fEarliestTime + s_dEpsilon || time < 0.0f)
        return FALSE;
    if (time < s_fEarliestTime)
        s_fEarliestTime = time;
    contact = &gaSphrContact[gSphrContactCount];
    contact->kind = kind;
    contact->point_in_world = *pointInWorld;
    contact->point_on_ray = *pointOnRay;
    contact->time = time;
    data = &gaSphrContactData[gSphrContactDataCount];
    data->cell_index = (ushort)cellIndex;
    data->polygon_index = (ushort)polygonIndex;
    data->vertex_offset = (ushort)vertexOffset;
    data->vertex_in_poly = (uchar)vertexInPoly;
    data->next = NO_NEXT_CONTACT_DATA;
    contact->first_contact_data = gSphrContactDataCount++;
    ++gSphrContactCount;
    return TRUE;
}

static void MarkCells(const int *cellOutput, int count, int mark)
{
    int i;

    for (i = 0; i < count; ++i) {
        if (mark)
            wr_cell[cellOutput[i]]->flags |= CELL_TRAVERSED;
        else
            wr_cell[cellOutput[i]]->flags &= ~CELL_TRAVERSED;
    }
}

static inline int IsSolid(const PortalCell *cell, int polygonIndex)
{
    return polygonIndex < cell->num_polys - cell->num_portal_polys ||
           (cell->poly_list[polygonIndex].flags & s_PortalFlags) != 0;
}

// The sphere meets the plane at one point: the polygons of the plane
// containing it. A portal there adds its cell; a solid polygon (or a
// portal with one of the flags) ends the plane's tests.
static int TestPolygonsInPlane(int cellIndex, int planeIndex, int *cellOutput, int *cellCount)
{
    const PortalCell *cell = wr_cell[cellIndex];
    const PortalPlane *plane = &cell->plane_list[planeIndex];
    float normDotCast = Dot(&s_CastUnitDirection, &plane->normal), time;
    mxs_vector onRay, contactPoint;
    int i, vertexOffset = 0;

    if (normDotCast < PARALLEL_EPSILON && normDotCast > -PARALLEL_EPSILON)
        return FALSE;
    normDotCast *= s_fCastLength;
    time = (Dot(&plane->normal, &s_StartPoint) + plane->plane_constant - s_fRadius) / -normDotCast;
    onRay.x = s_StartPoint.x + s_CastVector.x * time;
    onRay.y = s_StartPoint.y + s_CastVector.y * time;
    onRay.z = s_StartPoint.z + s_CastVector.z * time;
    contactPoint.x = onRay.x - plane->normal.x * s_fRadius;
    contactPoint.y = onRay.y - plane->normal.y * s_fRadius;
    contactPoint.z = onRay.z - plane->normal.z * s_fRadius;
    for (i = 0; i < cell->num_polys; vertexOffset += cell->poly_list[i].num_vertices, ++i) {
        const PortalPolygon *polygon = &cell->poly_list[i];

        if (polygon->planeid != planeIndex || !PortalPointInPolygon(&contactPoint, cell, polygon, vertexOffset))
            continue;
        if (IsSolid(cell, i)) {
            if (RegisterContact(kSphrPolygon, &contactPoint, &onRay, cellIndex, i, vertexOffset, 0, time))
                return TRUE;
        } else
            AddCellToList(polygon->destination, time, cellOutput, cellCount);
    }
    return FALSE;
}

// Signed distance of the cast's line from the edge's line, along their
// common perpendicular (pointing from the edge to the cast).
static double ClosestApproach(const sDVec *v1, const sDVec *edgeUnit, sDVec *approachUnit, sDVec *edgeBaseToRayBase)
{
    sDVec approach;

    DCross(&approach, &s_dCastUnitDirection, edgeUnit);
    if (DNorm(approachUnit, &approach) < SPHR_EPSILON)
        return REALLY_JUST_AMAZINGLY_BIG;
    edgeBaseToRayBase->x = s_dStartPoint.x - v1->x;
    edgeBaseToRayBase->y = s_dStartPoint.y - v1->y;
    edgeBaseToRayBase->z = s_dStartPoint.z - v1->z;
    return DDot(edgeBaseToRayBase, approachUnit);
}

static int TestEdgesInPlane(int cellIndex, int planeIndex, int *cellOutput, int *cellCount)
{
    const PortalCell *cell = wr_cell[cellIndex];
    const uchar *vertexList = cell->vertex_list;
    int i, vertexOffset = 0;

    for (i = 0; i < cell->num_polys; vertexOffset += cell->poly_list[i].num_vertices, ++i) {
        const PortalPolygon *polygon = &cell->poly_list[i];
        int numSides = polygon->num_vertices, start, end;

        if (polygon->planeid != planeIndex)
            continue;
        start = numSides - 1;
        for (end = 0; end < numSides; start = end, ++end) {
            uchar startOffset = vertexList[vertexOffset + start], endOffset = vertexList[vertexOffset + end];
            sDVec startVertex, endVertex, edgeDirection, edgeUnit, approachUnit, edgeBaseToRayBase = { 0, 0, 0 };
            sDVec perpToCast, perpToEdge, projRadius, pointInWorld, pointOnRay;
            double approach, alongEdge, projRadiusLength, rayToContact, timeAlongEdge, time;

            if ((s_aVertexFlags[startOffset] & s_aVertexFlags[endOffset] & VERTEX_BBOX) != 0)
                continue;
            ToD(&startVertex, &cell->vpool[startOffset]);
            ToD(&endVertex, &cell->vpool[endOffset]);
            edgeDirection.x = endVertex.x - startVertex.x;
            edgeDirection.y = endVertex.y - startVertex.y;
            edgeDirection.z = endVertex.z - startVertex.z;
            DNorm(&edgeUnit, &edgeDirection);
            approach = ClosestApproach(&startVertex, &edgeUnit, &approachUnit, &edgeBaseToRayBase);
            if (fabs(approach) > s_fRadius)
                continue;
            // In the plane through the edge, perpendicular to the cast.
            DCross(&perpToCast, &approachUnit, &s_dCastUnitDirection);
            DCross(&perpToEdge, &approachUnit, &edgeUnit);
            alongEdge = DDot(&edgeBaseToRayBase, &perpToCast);
            projRadiusLength = sqrt(s_fRadiusSquared - approach * approach);
            projRadius.x = perpToEdge.x * projRadiusLength;
            projRadius.y = perpToEdge.y * projRadiusLength;
            projRadius.z = perpToEdge.z * projRadiusLength;
            rayToContact = DDot(&projRadius, &perpToCast);
            timeAlongEdge = (alongEdge - rayToContact) / DDot(&edgeDirection, &perpToCast);
            if (timeAlongEdge < 0.0 || timeAlongEdge > 1.0)
                continue;
            pointInWorld.x = startVertex.x + edgeDirection.x * timeAlongEdge;
            pointInWorld.y = startVertex.y + edgeDirection.y * timeAlongEdge;
            pointInWorld.z = startVertex.z + edgeDirection.z * timeAlongEdge;
            pointOnRay.x = pointInWorld.x + approachUnit.x * approach + projRadius.x;
            pointOnRay.y = pointInWorld.y + approachUnit.y * approach + projRadius.y;
            pointOnRay.z = pointInWorld.z + approachUnit.z * approach + projRadius.z;
            time = (DDot(&pointOnRay, &s_dCastUnitDirection) + s_fBasePlaneConstant) / s_fCastLength;
            if (IsSolid(cell, i)) {
                mxs_vector inWorld, onRay;

                inWorld.x = (float)pointInWorld.x;
                inWorld.y = (float)pointInWorld.y;
                inWorld.z = (float)pointInWorld.z;
                onRay.x = (float)pointOnRay.x;
                onRay.y = (float)pointOnRay.y;
                onRay.z = (float)pointOnRay.z;
                if (RegisterContact(kSphrEdge, &inWorld, &onRay, cellIndex, i, vertexOffset, start, (float)time))
                    return TRUE;
            } else
                AddCellToList(polygon->destination, (float)time, cellOutput, cellCount);
        }
    }
    return FALSE;
}

// Is the point inside the cast's cigar? Then its distance along the cast
// from the base plane and its squared distance from the cast's line.
static int VertexCloseToRay(const mxs_vector *point, float *baseDist, float *rayDistSquared)
{
    float toBase = Dot(point, &s_CastUnitDirection) + s_fBasePlaneConstant, toRay;

    if (toBase < -s_dEpsilon || toBase > s_fCastLength + s_fRadius)
        return FALSE;
    toRay = Dist2(point, &s_StartPoint) - toBase * toBase;
    if (toRay > s_fRadiusSquared)
        return FALSE;
    if (toBase > s_fCastLength && Dist2(point, &s_EndPoint) > s_fRadiusSquared)
        return FALSE;
    *baseDist = toBase;
    *rayDistSquared = toRay;
    return TRUE;
}

static void TestVerticesInPlane(int cellIndex, int planeIndex, int *cellOutput, int *cellCount)
{
    const PortalCell *cell = wr_cell[cellIndex];
    int i, k, vertexOffset = 0;

    for (i = 0; i < cell->num_polys; vertexOffset += cell->poly_list[i].num_vertices, ++i) {
        const PortalPolygon *polygon = &cell->poly_list[i];

        if (polygon->planeid != planeIndex)
            continue;
        for (k = 0; k < polygon->num_vertices; ++k) {
            uchar index = cell->vertex_list[vertexOffset + k];
            const mxs_vector *vertex = &cell->vpool[index];
            float baseDist, rayDistSquared, time;
            mxs_vector onRay;

            if (s_aVertexFlags[index] & (VERTEX_BBOX | VERTEX_TESTED))
                continue;
            s_aVertexFlags[index] |= VERTEX_TESTED;
            if (!VertexCloseToRay(vertex, &baseDist, &rayDistSquared))
                continue;
            time = (baseDist - sqrtf(s_fRadiusSquared - rayDistSquared)) / s_fCastLength;
            onRay.x = s_StartPoint.x + s_CastVector.x * time;
            onRay.y = s_StartPoint.y + s_CastVector.y * time;
            onRay.z = s_StartPoint.z + s_CastVector.z * time;
            if (IsSolid(cell, i)) {
                if (RegisterContact(kSphrVertex, vertex, &onRay, cellIndex, i, vertexOffset, k, time))
                    return;
            } else
                AddCellToList(polygon->destination, time, cellOutput, cellCount);
        }
    }
}

// Only the contacts within the epsilon of the earliest remain, packed to
// the front.
static void FinalizeContacts(void)
{
    int i, valid = 0;

    if (s_fEarliestTime == (float)(NO_CONTACT - s_dEpsilon) || gSphrContactCount == 0)
        return;
    for (i = 0; i < gSphrContactCount; ++i)
        s_aContactValid[i] = gaSphrContact[i].time - s_dEpsilon <= s_fEarliestTime;
    for (i = 0; i < gSphrContactCount; ++i) {
        if (s_aContactValid[i])
            gaSphrContact[valid++] = gaSphrContact[i];
    }
    gSphrContactCount = valid;
}

// Dromed.exe 0x00452700
int SphrSpherecast(Location *startLoc, Location *endLoc, float sphereRadius, uchar flags, int *cellOutput,
                   int *cellOutputCount)
{
    static uchar planeHasSolidPolys[MAX_PLANES_PER_CELL];
    int cellIndex = CellFromLoc(startLoc), c, boxSet = FALSE, initialized = FALSE;
    Location sphereLoc;
    mxs_vector d;

    if (cellIndex == CELL_INVALID)
        return 0;
    gSphrContactCount = 0;
    s_StartPoint = startLoc->vec;
    s_EndPoint = endLoc->vec;
    s_fRadius = sphereRadius + SPHR_EPSILON;
    // A sphere around the whole cast gives the first cells.
    sphereLoc.vec = startLoc->vec;
    sphereLoc.cell = CELL_INVALID;
    sphereLoc.hint = (short)cellIndex;
    d.x = s_EndPoint.x - s_StartPoint.x;
    d.y = s_EndPoint.y - s_StartPoint.y;
    d.z = s_EndPoint.z - s_StartPoint.z;
    *cellOutputCount = portal_cells_intersecting_sphere(&sphereLoc, sqrtf(Dot(&d, &d)) + s_fRadius, cellOutput);
    MarkCells(cellOutput, *cellOutputCount, TRUE);
    for (c = 0; c < *cellOutputCount; ++c) {
        const PortalCell *cell = wr_cell[cellOutput[c]];
        int plane, i, vertexFlagsSet = FALSE;

        cellIndex = cellOutput[c];
        for (i = 0; i < cell->num_polys - cell->num_portal_polys; ++i)
            planeHasSolidPolys[cell->poly_list[i].planeid] = TRUE;
        for (plane = 0; plane < cell->num_planes; ++plane) {
            const PortalPlane *p = &cell->plane_list[plane];
            float startDistance;

            if (!planeHasSolidPolys[plane])
                continue;
            startDistance = Dot(&s_StartPoint, &p->normal) + p->plane_constant;
            if (startDistance < 0)
                continue;
            if (startDistance > s_fRadius && Dot(&s_EndPoint, &p->normal) + p->plane_constant > s_fRadius)
                continue;
            if (!initialized) {
                s_CastVector = d;
                s_fCastLength = sqrtf(Dot(&d, &d));
                if (s_fCastLength > 0) {
                    s_CastUnitDirection.x = d.x / s_fCastLength;
                    s_CastUnitDirection.y = d.y / s_fCastLength;
                    s_CastUnitDirection.z = d.z / s_fCastLength;
                } else
                    s_CastUnitDirection.x = s_CastUnitDirection.y = s_CastUnitDirection.z = 0;
                ToD(&s_dCastUnitDirection, &s_CastUnitDirection);
                ToD(&s_dStartPoint, &s_StartPoint);
                s_dEpsilon = SPHR_EPSILON / s_fCastLength;
                s_fEarliestTime = (float)(NO_CONTACT - s_dEpsilon);
                s_fRadiusSquared = s_fRadius * s_fRadius;
                gSphrContactDataCount = 0;
                s_PortalFlags = flags;
                s_fBasePlaneConstant = -Dot(&s_CastUnitDirection, &s_StartPoint);
                initialized = TRUE;
            }
            if (TestPolygonsInPlane(cellIndex, plane, cellOutput, cellOutputCount))
                continue;
            if (!vertexFlagsSet) {
                if (!boxSet) {
                    SetRayBoundingBox();
                    boxSet = TRUE;
                }
                SetVertexBoundingBoxes(cell);
                vertexFlagsSet = TRUE;
            }
            if (TestEdgesInPlane(cellIndex, plane, cellOutput, cellOutputCount))
                continue;
            TestVerticesInPlane(cellIndex, plane, cellOutput, cellOutputCount);
        }
        memset(planeHasSolidPolys, 0, cell->num_planes);
    }
    MarkCells(cellOutput, *cellOutputCount, FALSE);
    if (initialized)
        FinalizeContacts();
    return gSphrContactCount;
}

// Dromed.exe 0x00454150
int SphrSpherecastStatic(Location *startLoc, Location *endLoc, float sphereRadius, uchar flags)
{
    return SphrSpherecast(startLoc, endLoc, sphereRadius, flags, gaSphrCellsReached, &gSphrCellCount);
}

// Dromed.exe 0x00454180
int SphrSphereInWorld(Location *centerLoc, float radius, uchar flags)
{
    int i, j;

    if (CellFromLoc(centerLoc) == CELL_INVALID)
        return FALSE;
    gSphrCellCount = portal_cells_intersecting_sphere(centerLoc, radius, gaSphrCellsReached);
    for (i = 0; i < gSphrCellCount; ++i) {
        const PortalCell *cell = wr_cell[gaSphrCellsReached[i]];
        int vertexOffset = 0, solid = cell->num_polys - cell->num_portal_polys;

        for (j = 0; j < cell->num_polys; vertexOffset += cell->poly_list[j].num_vertices, ++j) {
            if ((j < solid || (cell->poly_list[j].flags & flags) != 0) &&
                PolygonIntersectsSphere(cell, &cell->poly_list[j], vertexOffset, &centerLoc->vec, radius + SPHR_EPSILON))
                return FALSE;
        }
    }
    return TRUE;
}
