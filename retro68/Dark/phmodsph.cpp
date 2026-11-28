// Thief PPC: src\physics\phmodsph.cpp (Dromed.exe module phmodsph.obj),
// the sphere model's terrain tests: a submodel's move of the frame, cast
// against the world rep (spheres through the spherecaster, points as
// rays), becomes a collision at the earliest contact; and the sphere
// model's part of a PHYS_SYSTEM record.

#include "phmod.h"
#include "sphrcst.h"

#include <math.h>
#include <string.h>

#include "thief_platform.h"

// Dromed.exe 0x0051C5A0 (cPhysSphereModel::cPhysSphereModel(PhysReadWrite),
// after cPhysModel's part): a radius per submodel. Two submodels with the
// second's radius -1 are a sphere hat; otherwise a radius below 0.0001
// makes a point.
void PhysReadSphereModel(sPhysObjModel *model, PhysReadFunc read)
{
    uchar b[4 * PHYS_MAX_OBJ_SUBMODELS];
    int i;

    read(b, 4, (unsigned)model->numSubModels);
    for (i = 0; i < model->numSubModels; ++i) {
        uint u = ThiefReadLE32(b + 4 * i);

        memcpy(&model->radius[i], &u, 4);
    }
    if (model->numSubModels == 2 && model->radius[1] == -1.0f) {
        model->type[0] = model->type[1] = kPMT_SphereHat;
        return;
    }
    for (i = 0; i < model->numSubModels; ++i)
        model->type[i] = model->radius[i] < 0.0001f ? kPMT_Point : kPMT_Sphere;
}

static inline float Dot(const mxs_vector &a, const mxs_vector &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Dromed.exe 0x0051C800 (cPhysSphereModel::CheckTerrainCollision): TRUE
// and *clsn when the move from the submodel's location to its end hits
// the terrain between t0 and t0 + dt.
int PhysCheckTerrainCollision(sPhysModel *model, int i, float t0, float dt, sPhysClsn *clsn)
{
    sPhysSubModel *sub = &model->sub[i];
    const sSphrContact *contact;
    const sSphrContactData *data;
    Location startLoc, endLoc, postLoc;
    mxs_vector moveVec, collideVec;
    float moveLen;
    int count, j;

    ComputeCellForLocation(&sub->pos.loc);
    MakeHintedLocationFromVector(&startLoc, &sub->pos.loc.vec, &sub->pos.loc);
    MakeHintedLocationFromVector(&endLoc, &sub->pos.end.vec, &sub->pos.loc);
    if (sub->type == kPMT_Point) {
        Location hit;
        mxs_vector total, inside;
        float mag2Total, mag2Inside;

        if (PortalRaycast(&startLoc, &endLoc, &hit, TRUE))
            return FALSE;
        total.x = endLoc.vec.x - sub->pos.loc.vec.x;
        total.y = endLoc.vec.y - sub->pos.loc.vec.y;
        total.z = endLoc.vec.z - sub->pos.loc.vec.z;
        inside.x = hit.vec.x - sub->pos.loc.vec.x;
        inside.y = hit.vec.y - sub->pos.loc.vec.y;
        inside.z = hit.vec.z - sub->pos.loc.vec.z;
        mag2Total = Dot(total, total);
        mag2Inside = Dot(inside, inside);
        if (PortalRaycastCell == CELL_INVALID || PortalRaycastFindPolygon() == -1)
            return FALSE;
        clsn->type = kPC_TerrainFace;
        clsn->t0 = t0;
        clsn->dt = fabsf(mag2Total) > 0 ? dt * sqrtf(mag2Inside / mag2Total) : 0;
        clsn->clsnPt = hit.vec;
        clsn->subModId = i;
        clsn->loc = hit.vec;
        clsn->cell = (short)PortalRaycastCell;
        clsn->poly = (short)PortalRaycastFindPolygon();
        clsn->normal = wr_cell[clsn->cell]->plane_list[wr_cell[clsn->cell]->poly_list[clsn->poly].planeid].normal;
        return TRUE;
    }
    count = SphrSpherecastStatic(&sub->pos.loc, &endLoc, sub->radius, 0);
    if (count == 0)
        return FALSE;
    contact = &gaSphrContact[0];
    for (j = 1; j < count; ++j) {
        if (gaSphrContact[j].time < contact->time)
            contact = &gaSphrContact[j];
    }
    data = &gaSphrContactData[contact->first_contact_data];
    if (model->collisionCount > kMaxFrameCollisions) {
        PhysCreateFaceContact(model, i, data->cell_index, data->polygon_index);
        PhysEmergencyStop(model, i);
        // A collision without data (NULL in the original): ResolveCollisions
        // drops it for its dt.
        clsn->t0 = t0;
        clsn->dt = -1.0f;
        clsn->subModId = i;
        return TRUE;
    }
    // Stop 0.01 short of the contact.
    moveVec.x = contact->point_on_ray.x - sub->pos.loc.vec.x;
    moveVec.y = contact->point_on_ray.y - sub->pos.loc.vec.y;
    moveVec.z = contact->point_on_ray.z - sub->pos.loc.vec.z;
    moveLen = sqrtf(Dot(moveVec, moveVec));
    if (moveLen > 0.0f) {
        float backup = (moveLen < 0.01f ? moveLen : 0.01f) / moveLen;

        moveVec.x -= moveVec.x * backup;
        moveVec.y -= moveVec.y * backup;
        moveVec.z -= moveVec.z * backup;
    } else
        moveVec.x = moveVec.y = moveVec.z = 0;
    collideVec.x = sub->pos.loc.vec.x + moveVec.x;
    collideVec.y = sub->pos.loc.vec.y + moveVec.y;
    collideVec.z = sub->pos.loc.vec.z + moveVec.z;
    MakeHintedLocationFromVector(&postLoc, &collideVec, &sub->pos.loc);
    if (!SphrSphereInWorld(&postLoc, sub->radius, 0)) {
        PhysEmergencyStop(model, i);
        return FALSE;
    }
    clsn->t0 = t0;
    clsn->dt = contact->time * dt;
    clsn->clsnPt = contact->point_in_world;
    clsn->subModId = i;
    clsn->loc = collideVec;
    clsn->cell = (short)data->cell_index;
    clsn->poly = (short)data->polygon_index;
    // cPhysTerrPolyList::GetNormal: the polygon's normal, the edge's or
    // the vertex's towards the sphere.
    switch (contact->kind) {
    case kSphrPolygon:
        clsn->type = kPC_TerrainFace;
        clsn->normal = wr_cell[clsn->cell]->plane_list[wr_cell[clsn->cell]->poly_list[clsn->poly].planeid].normal;
        break;
    case kSphrEdge: {
        const PortalCell *cell = wr_cell[clsn->cell];
        int n = cell->poly_list[clsn->poly].num_vertices;
        sPhysEdgeContact edge;

        clsn->type = kPC_TerrainEdge;
        edge.start = cell->vpool[cell->vertex_list[data->vertex_offset + data->vertex_in_poly]];
        edge.end = cell->vpool[cell->vertex_list[data->vertex_offset + (data->vertex_in_poly + 1) % n]];
        clsn->edgeStart = edge.start;
        clsn->edgeEnd = edge.end;
        clsn->normal = PhysEdgeNormal(&edge, collideVec);
        break;
    }
    default: {
        sPhysVertexContact vertex;

        clsn->type = kPC_TerrainVertex;
        vertex.point = contact->point_in_world;
        clsn->vertex = vertex.point;
        clsn->normal = PhysVertexNormal(&vertex, collideVec);
        break;
    }
    }
    return TRUE;
}

// Dromed.exe cPhysSphereModel::TerrainDistance(int, cFaceContact *)
float PhysTerrainDistance(const sPhysModel *model, int i, const sPhysFaceContact *face)
{
    return Dot(model->sub[i].pos.loc.vec, face->plane.normal) + face->plane.d - model->sub[i].radius;
}
