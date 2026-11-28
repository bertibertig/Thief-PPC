// Thief PPC: src\physics\phcontct.cpp (Dromed.exe module phcontct.obj):
// the geometry of terrain contacts (cFaceContact, cEdgeContact,
// cVertexContact), an OBB's face as a contact, and the object contacts
// (cPhysContactLinks: which submodel touches which other model's). The
// original keeps them in lists per submodel (cFaceContactList ...); the
// port keeps small arrays in the submodel (phmod.cpp).

#include "phmod.h"
#include "phmsg.h"

#include <math.h>
#include <string.h>

// cFaceContact::cFaceContact(int, int): the polygon's plane and the planes
// through its edges, facing away from its centre. The texture's friction
// object (GetTextureObj) is not kept: every texture has friction 1 so far.
void PhysMakeFaceContact(sPhysFaceContact *contact, int cellID, int polyID)
{
    const PortalCell *cell = wr_cell[cellID];
    const PortalPolygon *pgon = &cell->poly_list[polyID];
    const PortalPlane *plane = &cell->plane_list[pgon->planeid];
    mxs_vector center = { 0, 0, 0 };
    int start = 0, i, n = pgon->num_vertices;

    contact->cell = (short)cellID;
    contact->poly = (short)polyID;
    contact->plane.normal = plane->normal;
    contact->plane.d = plane->plane_constant;
    for (i = 0; i < polyID; ++i)
        start += cell->poly_list[i].num_vertices;
    for (i = 0; i < n; ++i) {
        const mxs_vector *v = &cell->vpool[cell->vertex_list[start + i]];

        center.x += v->x;
        center.y += v->y;
        center.z += v->z;
    }
    center.x /= n;
    center.y /= n;
    center.z /= n;
    if (n > PHYS_MAX_EDGES)
        n = PHYS_MAX_EDGES;
    contact->numEdges = n;
    for (i = 0; i < n; ++i) {
        const mxs_vector *a = &cell->vpool[cell->vertex_list[start + i]];
        const mxs_vector *b = &cell->vpool[cell->vertex_list[start + (i + 1) % pgon->num_vertices]];
        const mxs_vector *fn = &plane->normal;
        sPhysFacePlane *edge = &contact->edges[i];
        mxs_vector e = { b->x - a->x, b->y - a->y, b->z - a->z };
        float len;

        edge->normal.x = fn->y * e.z - fn->z * e.y;
        edge->normal.y = fn->z * e.x - fn->x * e.z;
        edge->normal.z = fn->x * e.y - fn->y * e.x;
        len = sqrtf(edge->normal.x * edge->normal.x + edge->normal.y * edge->normal.y + edge->normal.z * edge->normal.z);
        if (len > 0) {
            edge->normal.x /= len;
            edge->normal.y /= len;
            edge->normal.z /= len;
        }
        edge->d = edge->normal.x * a->x + edge->normal.y * a->y + edge->normal.z * a->z;
        if (edge->normal.x * center.x + edge->normal.y * center.y + edge->normal.z * center.z - edge->d > 0) {
            edge->normal.x = -edge->normal.x;
            edge->normal.y = -edge->normal.y;
            edge->normal.z = -edge->normal.z;
            edge->d = -edge->d;
        }
    }
}

// cEdgeContact::GetNormal: from the edge's line to the point.
mxs_vector PhysEdgeNormal(const sPhysEdgeContact *edge, const mxs_vector &pt)
{
    mxs_vector v = { edge->end.x - edge->start.x, edge->end.y - edge->start.y, edge->end.z - edge->start.z };
    mxs_vector v1 = { pt.x - edge->start.x, pt.y - edge->start.y, pt.z - edge->start.z };
    mxs_vector cross, norm;
    float len;

    cross.x = v.y * v1.z - v.z * v1.y;
    cross.y = v.z * v1.x - v.x * v1.z;
    cross.z = v.x * v1.y - v.y * v1.x;
    norm.x = cross.y * v.z - cross.z * v.y;
    norm.y = cross.z * v.x - cross.x * v.z;
    norm.z = cross.x * v.y - cross.y * v.x;
    len = sqrtf(norm.x * norm.x + norm.y * norm.y + norm.z * norm.z);
    if (len > 0) {
        norm.x /= len;
        norm.y /= len;
        norm.z /= len;
    }
    return norm;
}

// cEdgeContact::GetDist: to the segment (its ends past them).
float PhysEdgeDist(const sPhysEdgeContact *edge, const mxs_vector &pt)
{
    mxs_vector v1c = { pt.x - edge->start.x, pt.y - edge->start.y, pt.z - edge->start.z };
    mxs_vector v2c = { pt.x - edge->end.x, pt.y - edge->end.y, pt.z - edge->end.z };
    mxs_vector e = { edge->start.x - edge->end.x, edge->start.y - edge->end.y, edge->start.z - edge->end.z };
    mxs_vector n;

    if (v1c.x * e.x + v1c.y * e.y + v1c.z * e.z > 0.0f)
        return sqrtf(v1c.x * v1c.x + v1c.y * v1c.y + v1c.z * v1c.z);
    if (v2c.x * e.x + v2c.y * e.y + v2c.z * e.z < 0.0f)
        return sqrtf(v2c.x * v2c.x + v2c.y * v2c.y + v2c.z * v2c.z);
    n.x = v1c.y * e.z - v1c.z * e.y;
    n.y = v1c.z * e.x - v1c.x * e.z;
    n.z = v1c.x * e.y - v1c.y * e.x;
    return sqrtf((n.x * n.x + n.y * n.y + n.z * n.z) / (e.x * e.x + e.y * e.y + e.z * e.z));
}

// cVertexContact::GetNormal
mxs_vector PhysVertexNormal(const sPhysVertexContact *vertex, const mxs_vector &pt)
{
    mxs_vector n = { pt.x - vertex->point.x, pt.y - vertex->point.y, pt.z - vertex->point.z };
    float len = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);

    if (len > 0) {
        n.x /= len;
        n.y /= len;
        n.z /= len;
    }
    return n;
}

// Dromed.exe 0x00501370 (cFaceContact::cFaceContact(cPhysOBBModel *, int,
// int)): an OBB's face as a polygon, its plane (normal·p + d = 0, in the
// port's form) and the four planes of the neighbouring faces as its edges.
// The box's location now (the end-of-frame form is for a moving box).
void PhysMakeOBBFaceContact(sPhysFaceContact *contact, const sPhysObjModel *model, int side)
{
    mxs_vector normals[6];
    float constants[6];
    int i;

    PhysOBBGetNormals(model, normals);
    PhysOBBGetConstants(model, normals, constants);
    contact->cell = contact->poly = -1;
    contact->plane.normal = normals[side];
    contact->plane.d = -constants[side];
    contact->numEdges = 0;
    for (i = 0; i < 6; ++i) {
        if (i % 3 == side % 3)
            continue;
        contact->edges[contact->numEdges].normal = normals[i];
        contact->edges[contact->numEdges].d = constants[i];
        ++contact->numEdges;
    }
}

// The contact's type as the scripts get it (phmsg.h kContact*).
static int ContactType(const sPhysObjModel *model2, int subModId2)
{
    if (model2->type[0] == kPMT_OBB)
        return kContactOBB;
    if (model2->type[subModId2] == kPMT_SphereHat)
        return kContactSphereHat;
    return kContactSphere;
}

// Dromed.exe 0x00500B60 (CreateObjectContact): the moving model's
// submodel and the object's, once; both objects get PhysContactCreate.
// The original links both ways (cPhysContactLinks); the port keeps the
// side of the model that moves (the player's, an awake object's
// simulation, phcore.cpp).
void PhysCreateObjectContact(sPhysModel *model, int subModId, sPhysObjModel *model2, int subModId2)
{
    sPhysSubModel *sub = &model->sub[subModId];
    int i, type;

    for (i = 0; i < sub->numObj; ++i) {
        if (sub->obj[i].model == model2 && sub->obj[i].subModId == subModId2)
            return;
    }
    if (sub->numObj == PHYS_MAX_CONTACTS)
        return;
    sub->obj[sub->numObj].model = model2;
    sub->obj[sub->numObj].subModId = subModId2;
    ++sub->numObj;
    type = ContactType(model2, subModId2);
    PhysMessageContactCreate(model->obj, subModId, type, model2->obj, subModId2);
    PhysMessageContactCreate(model2->obj, subModId2, type, model->obj, subModId);
}

// Dromed.exe 0x00500CC0 (DestroyObjectContact): both get
// PhysContactDestroy.
void PhysDestroyObjectContact(sPhysModel *model, int subModId, int index)
{
    sPhysSubModel *sub = &model->sub[subModId];
    sPhysObjModel *model2 = sub->obj[index].model;
    int subModId2 = sub->obj[index].subModId, type = ContactType(model2, subModId2);

    memmove(&sub->obj[index], &sub->obj[index + 1], (sub->numObj - index - 1) * sizeof(sub->obj[0]));
    --sub->numObj;
    PhysMessageContactDestroy(model->obj, subModId, type, model2->obj, subModId2);
    PhysMessageContactDestroy(model2->obj, subModId2, type, model->obj, subModId);
}

// DestroyAllObjectContacts (phcontct.cpp)
void PhysDestroyAllObjectContacts(sPhysModel *model, int subModId)
{
    while (model->sub[subModId].numObj > 0)
        PhysDestroyObjectContact(model, subModId, model->sub[subModId].numObj - 1);
}

// cPhysModel::InObjectContact
int PhysInObjectContact(const sPhysModel *model)
{
    int i;

    for (i = 0; i < model->numSubModels; ++i) {
        if (model->sub[i].numObj)
            return TRUE;
    }
    return FALSE;
}
