/* Thief PPC: src\render\camera.c (Dromed.exe module camera.obj): the
 * camera (camera.h).
 *
 * Not reconstructed: CameraSave and CameraLoad (0x00407910, 0x00407A30:
 * the location as hex into a dump file and back, editor commands), and
 * the zoom's use (it stays 1). */

#include "camera.h"

#include <math.h>

#include "config.h"
#include "lg.h"
#include "objpos.h"
#include "physapi.h"
#include "playrobj.h"

/* Dromed.exe 0x0069FBE0, 0x0069FC28: each mode's offset in the camera's
 * own frame and its angle offset; the last mode's come from the config's
 * user_camera_offset. */
static mxs_vector CameraPosOffsets[kCameraNumModes] = {
    { 0, 0, 0 }, { -5.0f, 0, 3.0f }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }
};
static mxs_angvec CameraAngOffsets[kCameraNumModes] = {
    { 0, 0, 0 }, { 0, 0x800, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }
};

/* mx_ang2mat: Rz(tz)·Ry(ty)·Rx(tx), the columns m[0..2]. */
static void AngToMat(const mxs_angvec *ang, mxs_vector m[3])
{
    const float toRad = 3.14159265f / 32768.0f;
    float h = ang->tz * toRad, p = (short)ang->ty * toRad, b = (short)ang->tx * toRad;
    float ch = cosf(h), sh = sinf(h), cp = cosf(p), sp = sinf(p), cb = cosf(b), sb = sinf(b);

    m[0].x = ch * cp;
    m[0].y = sh * cp;
    m[0].z = -sp;
    m[1].x = ch * sp * sb - sh * cb;
    m[1].y = sh * sp * sb + ch * cb;
    m[1].z = cp * sb;
    m[2].x = ch * sp * cb + sh * sb;
    m[2].y = sh * sp * cb - ch * sb;
    m[2].z = cp * cb;
}

static mxs_ang RadToAng(float radians)
{
    return (mxs_ang)(long)floorf(radians * (32768.0f / 3.14159265f) + 0.5f);
}

/* mx_mat2ang */
static void MatToAng(mxs_angvec *ang, const mxs_vector m[3])
{
    float s = -m[0].z;

    ang->ty = RadToAng(asinf(s > 1 ? 1 : s < -1 ? -1 : s));
    ang->tz = RadToAng(atan2f(m[0].y, m[0].x));
    ang->tx = RadToAng(atan2f(m[1].z, m[2].z));
}

static mxs_vector Cross(const mxs_vector *a, const mxs_vector *b)
{
    mxs_vector c;

    c.x = a->y * b->z - a->z * b->y;
    c.y = a->z * b->x - a->x * b->z;
    c.z = a->x * b->y - a->y * b->x;
    return c;
}

static float Mag2(const mxs_vector *v)
{
    return v->x * v->x + v->y * v->y + v->z * v->z;
}

/* Dromed.exe 0x00407380 */
Camera *CameraInit(const mxs_vector *pos, const mxs_angvec *ang, ObjID objid)
{
    Camera *cam = (Camera *)f_malloc(sizeof(Camera));
    int values[6], count = 6;

    if (cam != NULL) {
        cam->mode = kCameraFirstPerson;
        cam->zoom = 1.0f;
        cam->pos = *pos;
        cam->ang = *ang;
        cam->ang_off.tx = cam->ang_off.ty = cam->ang_off.tz = 0;
        cam->objid = objid;
        if (cam->mode == kCameraFirstPerson && PhysObjHasPhysics(cam->objid))
            PhysSetSubModRotation(cam->objid, 0, &cam->ang_off);
    }
    /* user_camera_offset x y z tx ty tz: the user mode's offsets. */
    if (config_get_value("user_camera_offset", CONFIG_INT_TYPE, values, &count)) {
        switch (count) {
        case 6:
            CameraAngOffsets[kCameraUser].tz = (mxs_ang)values[5];
            /* fall through */
        case 5:
            CameraAngOffsets[kCameraUser].ty = (mxs_ang)values[4];
            /* fall through */
        case 4:
            CameraAngOffsets[kCameraUser].tx = (mxs_ang)values[3];
            /* fall through */
        case 3:
            CameraPosOffsets[kCameraUser].z = (float)values[2];
            /* fall through */
        case 2:
            CameraPosOffsets[kCameraUser].y = (float)values[1];
            /* fall through */
        case 1:
            CameraPosOffsets[kCameraUser].x = (float)values[0];
        }
    }
    return cam;
}

/* Dromed.exe 0x004074A0 */
void CameraDestroy(Camera *cam)
{
    if (cam != NULL)
        f_free(cam);
}

/* Dromed.exe 0x004074C0 */
void CameraDetach(Camera *cam)
{
    if (cam != NULL) {
        cam->objid = OBJ_NULL;
        cam->mode = kCameraDetached;
    }
}

/* Dromed.exe 0x004074E0: first person on the player, attached otherwise. */
void CameraAttach(Camera *cam, ObjID objid)
{
    if (cam != NULL) {
        cam->objid = objid;
        cam->mode = objid != gPlayerObj ? kCameraAttached : kCameraFirstPerson;
    }
}

/* Dromed.exe 0x00407510 */
void CameraSetLocation(Camera *cam, const mxs_vector *pos, const mxs_angvec *ang)
{
    if (cam == NULL)
        return;
    if (pos != NULL)
        cam->pos = *pos;
    if (ang != NULL)
        cam->ang = *ang;
}

/* Dromed.exe 0x00407550 */
void CameraGetLocation(const Camera *cam, mxs_vector *pos, mxs_angvec *ang)
{
    if (cam == NULL)
        return;
    if (pos != NULL)
        *pos = cam->pos;
    if (ang != NULL)
        *ang = cam->ang;
}

/* Dromed.exe 0x00407590: on the player's physics the head's rotation. */
void CameraSetAngOffset(Camera *cam, const mxs_angvec *ang)
{
    if (cam == NULL || ang == NULL)
        return;
    if (cam->mode == kCameraFirstPerson && PhysObjHasPhysics(cam->objid)) {
        PhysSetSubModRotation(cam->objid, 0, ang);
        return;
    }
    cam->ang_off = *ang;
}

/* Dromed.exe 0x004075E0 */
void CameraGetAngOffset(const Camera *cam, mxs_angvec *ang)
{
    if (cam == NULL || ang == NULL)
        return;
    if (cam->mode == kCameraFirstPerson && PhysObjHasPhysics(cam->objid)) {
        PhysGetSubModRotation(cam->objid, 0, ang);
        return;
    }
    *ang = cam->ang_off;
}

/* Dromed.exe 0x00407630: the camera follows its object, then the mode's
 * offsets and the look offset. */
void CameraUpdate(Camera *cam)
{
    mxs_vector m[3], x, y, z;
    mxs_angvec look, head;
    Position *pos;

    if (cam == NULL || CameraGetObjID(cam) == OBJ_NULL)
        return;
    if (cam->mode == kCameraFirstPerson && PhysObjHasPhysics(cam->objid)) {
        PhysGetSubModLocation(cam->objid, 0, &cam->pos);
        PhysGetModRotation(cam->objid, &cam->ang);
        /* 1.37 reads the head's rotation here without using it; the look
         * offset below adds it. */
        PhysGetSubModRotation(cam->objid, 0, &head);
        (void)head;
        PhysAdjustPlayerHead(&cam->pos, &cam->ang);
    } else if (cam->mode == kCameraTracking && cam->objid != OBJ_NULL) {
        /* Port: an object without a position is not followed (1.37 reads
         * through the NULL). */
        if ((pos = ObjPosGet(cam->objid)) == NULL)
            return;
        x.x = pos->loc.vec.x - cam->pos.x;
        x.y = pos->loc.vec.y - cam->pos.y;
        x.z = pos->loc.vec.z - cam->pos.z;
        if (Mag2(&x) > 0) {
            float len = sqrtf(Mag2(&x));

            x.x /= len;
            x.y /= len;
            x.z /= len;
        }
        z.x = z.y = 0;
        z.z = 1;
        y = Cross(&z, &x);
        z = Cross(&x, &y);
        if (Mag2(&y) > 0 && Mag2(&z) > 0) {
            m[0] = x;
            m[1] = y;
            m[2] = z;
            MatToAng(&cam->ang, m);
        }
    } else if (cam->mode != kCameraDetached && (pos = ObjPosGet(cam->objid)) != NULL) {
        cam->pos = pos->loc.vec;
        cam->ang = pos->fac;
    }
    if (cam->mode != kCameraFirstPerson) {
        const mxs_vector *off = &CameraPosOffsets[cam->mode];
        const mxs_angvec *angOff = &CameraAngOffsets[cam->mode];

        AngToMat(&cam->ang, m);
        cam->pos.x += m[0].x * off->x + m[1].x * off->y + m[2].x * off->z;
        cam->pos.y += m[0].y * off->x + m[1].y * off->y + m[2].y * off->z;
        cam->pos.z += m[0].z * off->x + m[1].z * off->y + m[2].z * off->z;
        cam->ang.tx = (mxs_ang)(cam->ang.tx + angOff->tx);
        cam->ang.ty = (mxs_ang)(cam->ang.ty + angOff->ty);
        cam->ang.tz = (mxs_ang)(cam->ang.tz + angOff->tz);
    }
    CameraGetAngOffset(cam, &look);
    cam->ang.tx = (mxs_ang)(cam->ang.tx + look.tx);
    cam->ang.ty = (mxs_ang)(cam->ang.ty + look.ty);
    cam->ang.tz = (mxs_ang)(cam->ang.tz + look.tz);
}

/* Dromed.exe 0x004078E0 */
void CameraSetMode(Camera *cam, int mode)
{
    if (mode < kCameraNumModes)
        cam->mode = mode;
}

/* Dromed.exe 0x004078F0 */
int CameraGetMode(const Camera *cam)
{
    return cam->mode;
}

/* Dromed.exe 0x00407900 */
ObjID CameraGetObjID(const Camera *cam)
{
    return cam != NULL ? cam->objid : OBJ_NULL;
}
