// Thief PPC: stand-in for the creature system (Phase 3).
//
// The original keeps a cCreature per AI, rope and other jointed object
// and drives its multiped (mp library) with motions every frame. Until
// that runs, this stand-in reads the pose each creature was saved in and
// computes its joints the way the load does:
//
//   CRET_SYSTEM (CreaturesRead 0x0053BDF0, creature.cpp)
//     version s32; version >= 7: motion swizzle count s32 and entries
//     creature count s32, then per creature:
//       obj s32, type s32
//       version >= 3: torsos s32, limbs s32, torso[] (268 bytes),
//         limb[] (302 bytes), primScale f32
//       version >= 4: tracking obj s32, tracking location 3 f32,
//         head orientation 9 f32
//       version >= 8: physics scale f32; >= 9: ballistic style s32;
//       >= 10: maximum angular velocity s32
//       version >= 6: motor state (44 bytes), then the multiped's save
//         buffer: size s32, then (mp_read_multiped) global orientation
//         9 f32, joints s32, joint map u8[joints], relative orientations
//         4 f32 (w x y z) per joint and one for the root, motion list
//
//   torso   joint s32, parent s32, fixed points s32, joint ids s32[16],
//           points 3 f32 [16]
//   limb    torso s32, bend s32, segments s32, joint ids s16[17],
//           unit vectors 3 f32 [16], lengths f32[16] (packed)
//
// mp_read_multiped (0x00612E60) applies the relative orientations with
// the global position at zero (mp_apply_motion 0x006147E0): the root
// quaternion is the world orientation, each torso's is its own times its
// parent's, each limb segment's its own times the previous one's; fixed
// points and segment ends are rotated by those orientations. The root joint is the butt;
// MoveButt (0x0053D7E0) then puts it at the object's position. The
// quaternion product and matrix are qt.c's quat_mul (0x00613520) and
// quat_to_matrix (0x00613280), the bend quat_slerp (0x00613910).
//
// The training mission's saved poses are the rest pose (every joint's
// rotation the identity, only the root turned) with no motions: in the
// game the AI starts its idle motion at once. Until the AI and its motor
// run, the humanoids play the idle schema here.
//
// The joint parents (pJointParents of the creature descriptors) are those
// of the humanoid (DromEd.exe 0x006E31A8) and the rope (0x006E7A08), the
// types the training mission has; other types are left out.

#include "UnportedCreatures.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motdb.h"
#include "UnportedObjects.h"
#include "tagfile.h"

enum { kCretHumanoid = 0, kCretRope = 10 };

#define TORSO_SIZE 268
#define LIMB_SIZE 302
#define MOTOR_SIZE 44
#define TORSO_POINTS 16
#define LIMB_SEGS 16

static const int s_aHumanoidParents[20] = {
    2, 3, 4, 5, 6, 7, 8, 8, 8, 18, 18, 18, 10, 11, 12, 13, 14, 15, 8, 9,
};

static const int s_aRopeParents[9] = { 0, 0, 1, 2, 3, 4, 5, 6, 7 };

static sStandInCreature *s_pCreature;
static int s_nCreatures;

static ulong LE32(const uchar *p)
{
    return (ulong)p[0] | (ulong)p[1] << 8 | (ulong)p[2] << 16 | (ulong)p[3] << 24;
}

static ushort LE16(const uchar *p)
{
    return (ushort)(p[0] | p[1] << 8);
}

static float LEFloat(const uchar *p)
{
    ulong u = LE32(p);
    float f;

    memcpy(&f, &u, 4);
    return f;
}

static void LEVector(const uchar *p, mxs_vector *v)
{
    v->x = LEFloat(p);
    v->y = LEFloat(p + 4);
    v->z = LEFloat(p + 8);
}

// A whole block, NULL when missing.
static uchar *ReadBlock(ITagFile *file, const char *name, ulong *size)
{
    TagFileTag tag;
    VersionNum version = { 0x7FFF, 0 };
    uchar *data;

    memset(&tag, 0, sizeof(tag));
    strncpy(tag.label, name, sizeof(tag.label));
    *size = 0;
    if (file == NULL || file->OpenBlock(&tag, &version) != 0)
        return NULL;
    *size = file->TellFromEnd();
    data = (uchar *)f_malloc(*size ? *size : 1);
    if (data && *size)
        file->Read((char *)data, (int)*size);
    file->CloseBlock();
    return data;
}

// quat_mul (0x00613520): dest = p q, w x y z.
static void QuatMul(float *dest, const float *p, const float *q)
{
    float r[4];

    r[0] = p[0] * q[0] - (p[1] * q[1] + p[2] * q[2] + p[3] * q[3]);
    r[1] = q[1] * p[0] + p[1] * q[0] + (p[2] * q[3] - p[3] * q[2]);
    r[2] = q[2] * p[0] + p[2] * q[0] + (p[3] * q[1] - p[1] * q[3]);
    r[3] = q[3] * p[0] + p[3] * q[0] + (p[1] * q[2] - p[2] * q[1]);
    memcpy(dest, r, sizeof(r));
}

// quat_to_matrix (0x00613280): m[3 * i + j] = mat[i][j], columns like
// mxs_matrix.
void CretQuatToMatrix(float *m, const float *q)
{
    float xs = q[1] * 2, ys = q[2] * 2, zs = q[3] * 2;
    float wx = q[0] * xs, wy = q[0] * ys, wz = q[0] * zs;
    float xx = q[1] * xs, xy = q[1] * ys, xz = q[1] * zs;
    float yy = q[2] * ys, yz = q[2] * zs, zz = q[3] * zs;

    m[0] = 1.0f - (yy + zz);
    m[3] = xy + wz;
    m[6] = xz - wy;
    m[1] = xy - wz;
    m[4] = 1.0f - (xx + zz);
    m[7] = yz + wx;
    m[2] = xz + wy;
    m[5] = yz - wx;
    m[8] = 1.0f - (xx + yy);
}

void CretSlerpMatrix(float *m, const float *q, float t)
{
    float r[4], c = q[0], s1, s2, omega, so;

    // From the identity: the shorter arc, as quat_slerp picks it.
    s1 = (1 - q[0]) * (1 - q[0]) + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    s2 = (1 + q[0]) * (1 + q[0]) + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    float sign = s1 > s2 ? -1.0f : 1.0f;

    c *= sign;
    if (1.0f - c > 1e-4f && 1.0f + c > 1e-4f) {
        omega = acosf(c);
        so = sinf(omega);
        s1 = sinf((1 - t) * omega) / so;
        s2 = sinf(t * omega) / so * sign;
    } else {
        s1 = 1 - t;
        s2 = t * sign;
    }
    r[0] = s1 + s2 * q[0];
    r[1] = s2 * q[1];
    r[2] = s2 * q[2];
    r[3] = s2 * q[3];
    CretQuatToMatrix(m, r);
}

static void MatMulVec(mxs_vector *out, const float *m, const mxs_vector *v)
{
    out->x = m[0] * v->x + m[3] * v->y + m[6] * v->z;
    out->y = m[1] * v->x + m[4] * v->y + m[7] * v->z;
    out->z = m[2] * v->x + m[5] * v->y + m[8] * v->z;
}

// mp_apply_motion (0x006147E0) with the global position at zero and no
// stop joint: rot is the relative orientations (one per joint and the
// root's). FALSE when a joint id is out of range.
static int ApplyPose(sStandInCreature *c, const float (*rot)[4])
{
    float q[CRET_MAX_JOINTS + 1][4], m[9];
    int nj = c->numJoints, torsos = c->numTorsos, limbs = c->numLimbs, i, j, joint, parent, k, next;
    const uchar *t = c->bones, *l = c->bones + torsos * TORSO_SIZE;
    mxs_vector v;

    memset(c->joint, 0, sizeof(c->joint));
    for (i = 0; i < nj; ++i) {
        q[i][0] = 1;
        q[i][1] = q[i][2] = q[i][3] = 0;
    }
    memcpy(q[nj], rot[nj], sizeof(q[nj]));
    for (i = 0; i < torsos; ++i, t += TORSO_SIZE) {
        joint = (int)LE32(t);
        parent = (int)LE32(t + 4);
        k = (int)LE32(t + 8);
        if (joint < 0 || joint >= nj || parent >= i || k < 0 || k > TORSO_POINTS)
            return FALSE;
        if (parent < 0)
            QuatMul(q[joint], rot[joint], q[nj]);
        else
            QuatMul(q[joint], rot[joint], q[LE32(t - (i - parent) * TORSO_SIZE)]);
        CretQuatToMatrix(m, q[joint]);
        for (j = 0; j < k; ++j) {
            int id = (int)LE32(t + 12 + j * 4);
            mxs_vector pt;

            if (id < 0 || id >= nj)
                return FALSE;
            LEVector(t + 12 + TORSO_POINTS * 4 + j * 12, &pt);
            MatMulVec(&v, m, &pt);
            c->joint[id].x = c->joint[joint].x + v.x;
            c->joint[id].y = c->joint[joint].y + v.y;
            c->joint[id].z = c->joint[joint].z + v.z;
        }
    }
    for (i = 0; i < limbs; ++i, l += LIMB_SIZE) {
        int torso = (int)LE32(l), segs = (int)LE32(l + 8), prev;

        if (torso < 0 || torso >= torsos || segs < 0 || segs > LIMB_SEGS)
            return FALSE;
        prev = (int)LE32(t - (torsos - torso) * TORSO_SIZE);
        for (j = 0; j < segs; ++j) {
            mxs_vector seg;
            float len;

            joint = (short)LE16(l + 12 + j * 2);
            next = (short)LE16(l + 12 + (j + 1) * 2);
            if (joint < 0 || joint >= nj || next < 0 || next >= nj)
                return FALSE;
            QuatMul(q[joint], rot[joint], q[prev]);
            LEVector(l + 46 + j * 12, &seg);
            len = LEFloat(l + 46 + LIMB_SEGS * 12 + j * 4);
            seg.x *= len;
            seg.y *= len;
            seg.z *= len;
            CretQuatToMatrix(m, q[joint]);
            MatMulVec(&v, m, &seg);
            c->joint[next].x = c->joint[joint].x + v.x;
            c->joint[next].y = c->joint[joint].y + v.y;
            c->joint[next].z = c->joint[joint].z + v.z;
            prev = joint;
        }
    }
    for (i = 0; i < nj; ++i)
        CretQuatToMatrix(c->orient[i], q[i]);
    return TRUE;
}

// The motion an idle creature plays. The original's AI asks its motor for
// the Stand action (aibasact.cpp kAIAT_Stand): the motion coordinator
// finds the actor type's best schema for the tag Stand 0, and the ground
// locomotion maneuver (mvrgloco.cpp) plays the gait's stride motion of it,
// offset 0 for a standing biped. Humanoids only (actor type
// kDATYPE_Humanoid, database category 0); the AI's other tags (alertness,
// weapon) and idle gestures are not there yet.
// The idle schema: the humanoid actor's tag database matched with Stand.
static const cMotionSchema *IdleSchema(const sStandInCreature *c)
{
    sTagDBInputTag tag;

    if (c->type != kCretHumanoid || (tag.type = (ulong)MotionDatabaseTagToken("Stand")) == (ulong)-1)
        return NULL;
    tag.value = 0;
    tag.flags = 0;
    tag.weight = 0;
    return MotionDatabaseGetBestMatch(0, &tag, 1);
}

// RandRange (rand.cpp 0x004011E0) stand-in until rand.cpp is reconstructed:
// the original seeds from the clock, so its sequence differs every run
// anyway; this one is fixed so test runs repeat.
static int RandRange(int low, int high)
{
    static ulong seed = 0x3039;

    seed = seed * 1103515245UL + 12345UL;
    return low + (int)((seed >> 16) % (ulong)(high - low + 1));
}

// cMotionSchema::GetRandomMotion (0x005364D0): every maneuver the motor
// starts (cSingleManeuver, cGroundActionManeuver) takes a random motion
// of its schema, so an idle AI changes between the schema's motions.
static int RandomMotion(const cMotionSchema *schema)
{
    if (schema == NULL || schema->numMotions <= 0)
        return -1;
    return MotionSchemaGetMotion(schema, RandRange(0, schema->numMotions - 1));
}

// quat_slerp (0x00613910): the shorter arc; nearly equal rotations
// interpolate linearly, nearly opposite ones go through a perpendicular
// quaternion.
static void QuatSlerp(float *dest, const float *q1, const float *q2, float t)
{
    float qs[4], s1 = 0, s2 = 0, c, omega, so;
    int k;

    for (k = 0; k < 4; ++k) {
        s1 += (q1[k] - q2[k]) * (q1[k] - q2[k]);
        s2 += (q1[k] + q2[k]) * (q1[k] + q2[k]);
    }
    for (k = 0; k < 4; ++k)
        qs[k] = s1 > s2 ? -q2[k] : q2[k];
    c = q1[0] * qs[0] + q1[1] * qs[1] + q1[2] * qs[2] + q1[3] * qs[3];
    if (1.0f + c > 0.00001f) {
        if (1.0f - c > 0.00001f) {
            omega = acosf(c);
            so = sinf(omega);
            s1 = sinf((1.0f - t) * omega) / so;
            s2 = sinf(t * omega) / so;
        } else {
            s1 = 1.0f - t;
            s2 = t;
        }
        for (k = 0; k < 4; ++k)
            dest[k] = s1 * q1[k] + s2 * qs[k];
        return;
    }
    qs[0] = q1[3];
    qs[1] = -q1[2];
    qs[2] = q1[1];
    qs[3] = -q1[0];
    s1 = sinf((1.0f - t) * 1.5707963f);
    s2 = sinf(t * 1.5707963f);
    for (k = 0; k < 4; ++k)
        dest[k] = s1 * q1[k] + s2 * qs[k];
}

// quat_from_matrix of mx_mk_rot_z_mat (radians).
static void QuatRotZ(float *q, float angle)
{
    q[0] = cosf(angle * 0.5f);
    q[1] = q[2] = 0;
    q[3] = -sinf(angle * 0.5f);
}

// MotRootRotCallback (0x00538390), not ballistic: the motion's end heading
// (sMotStuff, 65536 per turn) reached in proportion to frame / frames.
static void MotRootRot(int motion, const sMpsMotion *m, float frame, float *q)
{
    const sMotStuff *stuff = MotionSetStuff(motion);
    float end[4], identity[4] = { 1, 0, 0, 0 };

    if (stuff == NULL || stuff->endDirAction == 0) {
        memcpy(q, identity, sizeof(identity));
        return;
    }
    QuatRotZ(end, (float)stuff->endDirAction * (6.2831853f / 65536.0f));
    QuatSlerp(q, identity, end, frame / m->numFrames);
}

// mp_evaluate_motion (0x00614E90) for a whole-body capture motion, made
// absolute: the rotations of the frame nearest to frame (suspended: the
// last one), the root's turn times the base heading and the butt at the
// base position plus the translation turned by the base heading
// (mp_get_motion_data 0x00614AD0). HackMpUpdate's root hack (E398_HACK,
// MotCompRotCallback 0x00538110) takes the root's turn out of the butt
// joint's rotation. Joints without a component keep their saved
// rotation. A pose node (mp_setup_current_pose) is its saved rotations
// and position.
static void EvaluateNode(const sStandInCreature *c, const sStandInCreature::sCretMotionNode *n, unsigned long ms,
                         float (*rot)[4], mxs_vector *pos)
{
    const sMpsMotion *m = MotionSetGet(n->motion);
    int nj = c->numJoints, i;
    float frame, turn[4], q[4], mat[9];
    mxs_vector xlat;

    if (m == NULL || m->numComponents < 1 || m->numFrames < 1) {
        memcpy(rot, c->poseRot, sizeof(float) * 4 * (nj + 1));
        *pos = c->posePos;
        return;
    }
    frame = (float)(ms - n->start) * (float)m->freq / 1000.0f;
    frame = floorf(frame + 0.5f);
    if (frame > m->numFrames - 1)
        frame = m->numFrames - 1;
    memcpy(rot, c->rel, sizeof(float) * 4 * (nj + 1));
    MotRootRot(n->motion, m, frame, turn);
    for (i = 1; i < m->numComponents; ++i) {
        int joint = m->components[i].joint;

        if (joint < 0 || joint >= nj)
            continue;
        MotCompRot(m, &m->components[i], frame, rot[joint]);
        if (joint == c->rootJoint) {
            q[0] = turn[0];
            q[1] = -turn[1];
            q[2] = -turn[2];
            q[3] = -turn[3];
            QuatMul(rot[joint], rot[joint], q);
        }
    }
    QuatMul(rot[nj], turn, n->baseOrient);
    MotCompXlat(m, &m->components[0], frame, &xlat);
    CretQuatToMatrix(mat, n->baseOrient);
    MatMulVec(pos, mat, &xlat);
    pos->x += n->basePos.x;
    pos->y += n->basePos.y;
    pos->z += n->basePos.z;
}

// How far a motion moves the creature in the floor plane (sMotStuff).
static float MotionReach(int motion)
{
    const sMotStuff *stuff = MotionSetStuff(motion);

    return stuff ? sqrtf(stuff->xlat.x * stuff->xlat.x + stuff->xlat.y * stuff->xlat.y) : 0;
}

// mp_setup_motion (0x00613C50): a whole-body motion starts at the
// multiped's position, turned by its heading only (mp_get_heading
// 0x00615D30: the x axis of the root orientation in the floor plane; no
// heading when it tilts up more than 0.8).
static void StartNode(sStandInCreature *c, sStandInCreature::sCretMotionNode *n, int motion, unsigned long ms)
{
    float m[9], len;

    n->motion = motion;
    n->start = ms;
    n->basePos = c->pos;
    CretQuatToMatrix(m, c->root);
    len = sqrtf(m[0] * m[0] + m[1] * m[1]);
    if (m[2] > 0.8f || len == 0) {
        QuatRotZ(n->baseOrient, 0);
        return;
    }
    QuatRotZ(n->baseOrient, atan2f(m[1], m[0]));
}

// mp_update (0x006140A0) of the main motion list as the idle maneuvers
// fill it: a motion is over once its frame reaches frames - 0.5
// (mp_update_list 0x00614500); its end callback starts the next one
// (mp_start_motion 0x006139D0), the old one stays at its last frame and
// a transition of the new motion's blend length (sMotStuff, 500 ms)
// blends from it (mp_evaluate_transition 0x00615180, mp_blend_motions
// 0x00615290: every rotation slerped, the position interpolated, by the
// ramp (1 - cos(pi i / 255)) / 2 at i = time / duration * 255). The
// first motion blends from the saved pose. mp_apply_motion then poses
// the joints at the new position.
static void PoseFromMotion(sStandInCreature *c, unsigned long ms)
{
    const sMpsMotion *m = MotionSetGet(c->cur.motion);
    float rot[CRET_MAX_JOINTS + 1][4], from[CRET_MAX_JOINTS + 1][4];
    mxs_vector pos, fromPos;
    int nj = c->numJoints, i;

    if (m == NULL || m->numFrames < 1)
        return;
    if ((float)(ms - c->cur.start) * (float)m->freq / 1000.0f >= m->numFrames - 0.5f) {
        const sMotStuff *stuff;

        c->prev = c->cur;
        c->motion = RandomMotion(c->idle);
        StartNode(c, &c->cur, c->motion, ms);
        stuff = MotionSetStuff(c->motion);
        c->transStart = ms;
        c->transDuration = stuff ? stuff->blendLength : 0;
        c->reach = MotionReach(c->motion);
        ++c->moves;
    }
    EvaluateNode(c, &c->cur, ms, rot, &pos);
    if (c->transDuration != (unsigned long)-1) {
        unsigned long time = ms - c->transStart;

        if (time > c->transDuration) {
            c->transDuration = (unsigned long)-1;
        } else {
            int index = c->transDuration ? (int)floorf((float)time / (float)c->transDuration * 255.0f) : 255;
            float t = (1.0f - cosf(3.14159265f * (float)index / 255.0f)) * 0.5f;

            EvaluateNode(c, &c->prev, ms, from, &fromPos);
            for (i = 0; i <= nj; ++i)
                QuatSlerp(rot[i], from[i], rot[i], t);
            pos.x = fromPos.x + (pos.x - fromPos.x) * t;
            pos.y = fromPos.y + (pos.y - fromPos.y) * t;
            pos.z = fromPos.z + (pos.z - fromPos.z) * t;
        }
    }
    if (!ApplyPose(c, rot))
        return;
    c->pos = pos;
    memcpy(c->root, rot[nj], sizeof(c->root));
    for (i = 0; i < nj; ++i) {
        c->joint[i].x += pos.x;
        c->joint[i].y += pos.y;
        c->joint[i].z += pos.z;
    }
}

int StandInAnimateCreatures(unsigned long ms)
{
    int i, changed = FALSE;

    for (i = 0; i < s_nCreatures; ++i)
        if (s_pCreature[i].motion >= 0) {
            PoseFromMotion(&s_pCreature[i], ms);
            changed = TRUE;
        }
    return changed;
}

int StandInCreatureAnimated(long obj)
{
    const sStandInCreature *c = StandInCreature(obj);

    return c != NULL && c->motion >= 0;
}

static const sStandInObject *FindObject(long obj)
{
    int i;

    for (i = 0; i < StandInObjectCount(); ++i)
        if (StandInObject(i)->obj == obj)
            return StandInObject(i);
    return NULL;
}

int StandInLoadCreatures(ITagFile *mis)
{
    uchar *b;
    ulong size, p;
    long version, count, i;

    StandInFreeCreatures();
    if ((b = ReadBlock(mis, "CRET_SYSTEM", &size)) == NULL)
        return FALSE;
    p = 4;
    version = size >= 4 ? (long)LE32(b) : 0;
    if (version >= 7) {
        // sMotSwizzle: motion number s32, name char[16] (not used here).
        p += 4 + (size >= 8 ? LE32(b + 4) : 0) * 20;
    }
    if (version < 6 || p + 4 > size) {
        ThiefLogAlways("creatures: CRET_SYSTEM version %ld not read", version);
        f_free(b);
        return TRUE;
    }
    count = (long)LE32(b + p);
    p += 4;
    s_pCreature = (sStandInCreature *)f_malloc(sizeof(sStandInCreature) * (count > 0 ? count : 1));
    for (i = 0; i < count && p + 16 <= size; ++i) {
        sStandInCreature *c = &s_pCreature[s_nCreatures];
        const uchar *torsos;
        long nt, nl, buf;
        int j, nj;
        const sStandInObject *o;

        c->obj = (long)LE32(b + p);
        c->type = (int)LE32(b + p + 4);
        nt = (long)LE32(b + p + 8);
        nl = (long)LE32(b + p + 12);
        p += 16;
        if (nt < 1 || nl < 0 || nt > 16 || nl > 16 || p + nt * TORSO_SIZE + nl * LIMB_SIZE + 4 > size)
            break;
        torsos = b + p;
        p += nt * TORSO_SIZE + nl * LIMB_SIZE + 4;
        if (version >= 4)
            p += 4 + 12 + 36;
        if (version >= 8)
            p += 4;
        if (version >= 9)
            p += 4;
        if (version >= 10)
            p += 4;
        p += MOTOR_SIZE;
        if (p + 4 > size)
            break;
        buf = (long)LE32(b + p);
        p += 4;
        if (buf < 40 || p + buf > size)
            break;
        nj = (int)LE32(b + p + 36);
        if (nj > 0 && nj <= CRET_MAX_JOINTS && 40 + nj + 16 * (nj + 1) <= buf) {
            const uchar *qp = b + p + 40 + nj;

            c->numJoints = nj;
            for (j = 0; j <= nj; ++j) {
                c->rel[j][0] = LEFloat(qp + j * 16);
                c->rel[j][1] = LEFloat(qp + j * 16 + 4);
                c->rel[j][2] = LEFloat(qp + j * 16 + 8);
                c->rel[j][3] = LEFloat(qp + j * 16 + 12);
            }
            c->parent = c->type == kCretHumanoid && nj == 20 ? s_aHumanoidParents
                        : c->type == kCretRope && nj == 9    ? s_aRopeParents
                                                             : NULL;
            o = FindObject(c->obj);
            c->numTorsos = (int)nt;
            c->numLimbs = (int)nl;
            c->bones = (uchar *)f_malloc(nt * TORSO_SIZE + nl * LIMB_SIZE);
            memcpy(c->bones, torsos, nt * TORSO_SIZE + nl * LIMB_SIZE);
            c->motion = -1;
            if (c->parent && o && ApplyPose(c, c->rel)) {
                // MoveButt: the butt (root, at zero) to the object.
                c->pos = o->pos;
                for (j = 0; j < nj; ++j) {
                    c->joint[j].x += o->pos.x;
                    c->joint[j].y += o->pos.y;
                    c->joint[j].z += o->pos.z;
                }
                for (j = 0; j < nj && c->parent[j] != j; ++j)
                    ;
                c->rootJoint = j;
                memcpy(c->root, c->rel[nj], sizeof(c->root));
                memcpy(c->poseRot, c->rel, sizeof(float) * 4 * (nj + 1));
                c->posePos = c->pos;
                c->idle = IdleSchema(c);
                c->motion = RandomMotion(c->idle);
                c->prev.motion = -1;
                StartNode(c, &c->cur, c->motion, 0);
                c->transStart = 0;
                c->transDuration = MotionSetStuff(c->motion) ? MotionSetStuff(c->motion)->blendLength : 0;
                c->moves = 0;
                c->reach = MotionReach(c->motion);
                ThiefLog("creatures: obj %ld type %d at %.1f %.1f %.1f, motion %s", c->obj, c->type, o->pos.x,
                         o->pos.y, o->pos.z, c->motion >= 0 ? MotionSetName(c->motion) : "none");
                ++s_nCreatures;
            } else {
                f_free(c->bones);
                c->bones = NULL;
                ThiefLogAlways("creatures: obj %ld type %d (%d joints) left out", c->obj, c->type, nj);
            }
        }
        p += buf;
    }
    ThiefLogAlways("creatures: %d of %ld posed", s_nCreatures, count);
    f_free(b);
    return TRUE;
}

void StandInFreeCreatures(void)
{
    int i;

    for (i = 0; i < s_nCreatures; ++i)
        if (s_pCreature[i].bones)
            f_free(s_pCreature[i].bones);
    if (s_pCreature)
        f_free(s_pCreature);
    s_pCreature = NULL;
    s_nCreatures = 0;
}

const sStandInCreature *StandInCreature(long obj)
{
    int i;

    for (i = 0; i < s_nCreatures; ++i)
        if (s_pCreature[i].obj == obj)
            return &s_pCreature[i];
    return NULL;
}
