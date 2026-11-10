// Thief PPC: the motion manager's data (motion\motmngr.cpp, motdb.cpp,
// motschem.cpp, motset.cpp, motdmnge.c): the motion database from
// motiondb.bin, the motions' headers and their capture data (motions.crf).
#ifndef MOTDB_H
#define MOTDB_H

#include "namemap.h"
#include "tagdb.h"

class cZipStorage;

#define MT_CAPTURE 0

// mps_comp_motion: a joint's channel (component 0 carries the butt's
// translation, the others a joint's rotation); handle indexes the .mc
// table.
struct sMpsCompMotion {
    long type, joint;
    ulong handle;
};

struct sMpsMotionFlag {
    long frame;
    ulong flag;
};

// mps_motion (the capture motions only).
struct sMpsMotion {
    long type;
    ulong sig;
    float numFrames;
    long freq;                  // frames per second
    long motNum;
    char name[12];
    int numComponents, numFlags;
    sMpsCompMotion *components;
    sMpsMotionFlag *flags;
};

// sMotStuff
struct sMotStuff {
    ulong flags;
    ushort blendLength;
    ushort endDirAction;
    mxs_vector xlat;
    float duration;
};

// cMotionSchema
struct cMotionSchema {
    long archIndex, schemaID;
    ulong flags;
    float timeModifier, distModifier;
    int numMotions;
    long *motions;              // motion set indices
};

// MotionManagerLoad: motiondb.bin (game root or resname_base) and the
// archive of the motions' capture data; TRUE when the database loaded.
int MotionManagerLoad(cZipStorage *motions);
void MotionManagerClose(void);

// cMotionDatabase::GetBestMatch with kMMT_AbsoluteBest: the matching
// schema of the highest weight for the actor type, NULL when none.
const cMotionSchema *MotionDatabaseGetBestMatch(int actor, sTagDBInputTag *in, int n);
// A tag's token in the database (its type for sTagDBInputTag), -1 when
// unknown.
int MotionDatabaseTagToken(const char *name);
// cMotionSchema::GetMotion: the motion set index at offset, -1 when out of
// range.
int MotionSchemaGetMotion(const cMotionSchema *schema, int offset);

// The motion set.
const sMpsMotion *MotionSetGet(int motion);
// The motion's sMotStuff (blend length, end heading, ...), NULL when out
// of range.
const sMotStuff *MotionSetStuff(int motion);
const char *MotionSetName(int motion);

// MotCompRotCallback / MotCompXlatCallback: a channel's value at a frame,
// interpolated between whole frames (identity / zero when the data is
// missing). q is w x y z.
void MotCompRot(const sMpsMotion *m, const sMpsCompMotion *c, float frame, float q[4]);
void MotCompXlat(const sMpsMotion *m, const sMpsCompMotion *c, float frame, mxs_vector *v);

#endif
