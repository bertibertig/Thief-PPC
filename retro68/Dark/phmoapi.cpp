// Thief PPC: src\physics\phmoapi.cpp (Dromed.exe module phmoapi.obj), the
// player's motions as the camera sees them: the eye above the head
// submodel, and the head tilted along the neck when the motions move it
// away from above the body (strides, leaning). The motions themselves
// are in phmotion.cpp.

#include "phmod.h"
#include "physapi.h"

#include <math.h>

// InitPlayerMotion: gEyeLoc 0.8 (config "eyeloc").
static const float kEyeLoc = 0.8f;

mxs_vector PlayerGetEyeOffset(void)
{
    mxs_vector eye = { 0, 0, kEyeLoc };

    return eye;
}

static const float kDegToRad = 3.14159265f / 180.0f;

// mx_ang2mat: Rz(heading)·Ry(pitch)·Rx(bank), as columns m[0..2].
static void AngToMat(float heading, float pitch, float bank, mxs_vector m[3])
{
    float ch = cosf(heading * kDegToRad), sh = sinf(heading * kDegToRad);
    float cp = cosf(pitch * kDegToRad), sp = sinf(pitch * kDegToRad);
    float cb = cosf(bank * kDegToRad), sb = sinf(bank * kDegToRad);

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

static mxs_vector Cross(const mxs_vector &a, const mxs_vector &b)
{
    mxs_vector c = { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };

    return c;
}

// PhysAdjustPlayerHead's math in degrees; FALSE when only the eye moved.
static int AdjustHead(mxs_vector *pos, float *heading, float *pitch, float *bank)
{
    const sPhysModel *model = g_pPlayerModel;
    mxs_vector neck, objNeck, forward = { 1, 0, 0 }, xAxis, yAxis, head[3], out[3];
    float len, ch, sh;
    int i;

    pos->z += kEyeLoc;
    if (model == NULL || model->numSubModels < 3 || PhysModelIsMantling(model))
        return FALSE;
    neck.x = model->sub[PLAYER_HEAD].pos.loc.vec.x - model->pos.loc.vec.x - kGravityDir.x * 30.0f;
    neck.y = model->sub[PLAYER_HEAD].pos.loc.vec.y - model->pos.loc.vec.y - kGravityDir.y * 30.0f;
    neck.z = model->sub[PLAYER_HEAD].pos.loc.vec.z - model->pos.loc.vec.z - kGravityDir.z * 30.0f;
    len = sqrtf(neck.x * neck.x + neck.y * neck.y + neck.z * neck.z);
    neck.x /= len;
    neck.y /= len;
    neck.z /= len;
    // Into the player's frame: turned back by the heading.
    ch = cosf(-*heading * kDegToRad);
    sh = sinf(-*heading * kDegToRad);
    objNeck.x = ch * neck.x - sh * neck.y;
    objNeck.y = sh * neck.x + ch * neck.y;
    objNeck.z = neck.z;
    yAxis = Cross(objNeck, forward);
    xAxis = Cross(yAxis, objNeck);
    AngToMat(*heading, *pitch, *bank, head);
    // head · [x y neck]
    for (i = 0; i < 3; ++i) {
        const mxs_vector &d = i == 0 ? xAxis : i == 1 ? yAxis : objNeck;

        out[i].x = head[0].x * d.x + head[1].x * d.y + head[2].x * d.z;
        out[i].y = head[0].y * d.x + head[1].y * d.y + head[2].y * d.z;
        out[i].z = head[0].z * d.x + head[1].z * d.y + head[2].z * d.z;
    }
    // mx_mat2ang
    len = -out[0].z;
    *pitch = asinf(len > 1 ? 1 : len < -1 ? -1 : len) / kDegToRad;
    *heading = atan2f(out[0].y, out[0].x) / kDegToRad;
    if (*heading < 0)
        *heading += 360.0f;
    *bank = atan2f(out[1].z, out[2].z) / kDegToRad;
    return TRUE;
}

// Dromed.exe 0x00530650 (PhysAdjustPlayerHead): the eye 0.8 above the
// head; the neck (head minus body position, plus 30 up) in the player's
// own frame gives the head's tilt, added to the facing; not while
// mantling (the head leads the body up the ledge). Port: the mx
// angles become degrees for the float math and back (rounded, so that an
// upright head gives back the angles it got).
void PhysAdjustPlayerHead(mxs_vector *pos, mxs_angvec *ang)
{
    float heading = ang->tz * (360.0f / 65536.0f);
    float pitch = (short)ang->ty * (360.0f / 65536.0f);
    float bank = (short)ang->tx * (360.0f / 65536.0f);

    if (!AdjustHead(pos, &heading, &pitch, &bank))
        return;
    ang->tz = (mxs_ang)(long)floorf(heading * (65536.0f / 360.0f) + 0.5f);
    ang->ty = (mxs_ang)(long)floorf(pitch * (65536.0f / 360.0f) + 0.5f);
    ang->tx = (mxs_ang)(long)floorf(bank * (65536.0f / 360.0f) + 0.5f);
}

