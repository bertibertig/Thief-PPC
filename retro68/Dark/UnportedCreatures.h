// Thief PPC: stand-in for the creature system (UnportedCreatures.cpp): the
// pose each creature was saved in, as the mesh renderer's joint callbacks
// need it.
#ifndef UNPORTEDCREATURES_H
#define UNPORTEDCREATURES_H

#include "wrdb.h"

struct ITagFile;

#define CRET_MAX_JOINTS 48      // multiped.h MAX_JOINTS

struct sStandInCreature {
    long obj;
    int type;                   // index into the Dark creature descriptors
    int numJoints;
    mxs_vector joint[CRET_MAX_JOINTS];      // world positions
    float orient[CRET_MAX_JOINTS][9];       // world orientations, columns
    float rel[CRET_MAX_JOINTS + 1][4];      // mp rel_orients, w x y z
    const int *parent;                      // pJointParents
    unsigned long moves;                    // bumped when a motion starts
    float reach;                            // how far that motion moves
    // Private to UnportedCreatures.cpp: the torso and limb records, the
    // multiped's global position (the butt) and root orientation, the
    // idle schema, the motion played (-1: none) and the one it blends
    // from.
    uchar *bones;
    int numTorsos, numLimbs, rootJoint;
    mxs_vector pos;
    float root[4];
    const struct cMotionSchema *idle;
    int motion;
    struct sCretMotionNode {
        int motion;                         // -1: the pose rel/pos below
        unsigned long start;                // ms
        mxs_vector basePos;
        float baseOrient[4];
    } cur, prev;
    unsigned long transStart, transDuration;
    float poseRot[CRET_MAX_JOINTS + 1][4];  // mp_setup_current_pose
    mxs_vector posePos;
};

// CRET_SYSTEM of mis, placed at the objects' positions (StandInLoadObjects
// first); TRUE when the block was there.
int StandInLoadCreatures(ITagFile *mis);
void StandInFreeCreatures(void);
// The creature on obj, NULL when it is none or its type is not supported.
const sStandInCreature *StandInCreature(long obj);
// The motions at a time (milliseconds since the mission started): each
// creature with a motion is posed at that time's frame. TRUE when a pose
// changed.
int StandInAnimateCreatures(unsigned long ms);
// Whether the creature on obj plays a motion.
int StandInCreatureAnimated(long obj);
// qt.c quat_to_matrix (q: w x y z, m: columns).
void CretQuatToMatrix(float *m, const float *q);
// The matrix of quat_slerp(identity, q, t), as the stretchy segments
// bend their vertices (mm_transform_weighted_data_chunk).
void CretSlerpMatrix(float *m, const float *q, float t);

#endif
