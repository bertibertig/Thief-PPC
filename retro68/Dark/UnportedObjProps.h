// Thief PPC: stand-in accessors of the object properties the renderer
// reads (UnportedObjProps.cpp), until objpos, mnamprop, rendprop,
// scalprop, litprop and elitprop are reconstructed: the mission's objects
// that are drawn, with their values from the property system (their own
// or their donors').
#ifndef UNPORTEDOBJPROPS_H
#define UNPORTEDOBJPROPS_H

#include "wrdb.h"

struct ITagFile;

// rendprop.h kRenderXxx
enum { kRenderNormally, kRenderNotAtAll, kRenderUnlit, kRenderEditorOnly };

struct sStandInObject {
    long obj;
    mxs_vector pos;
    ushort bank, pitch, heading;   // 65536 = 360 degrees
    mxs_vector scale;              // Scale, (1, 1, 1) when not set
    char model[16];                // ModelName
    int renderType;                // RenderType
    float selfIllum;               // SelfIllum, 1 when not set
    int hasExtraLight;             // ExtraLight (not inherited)
    float extraLight;
    int extraAdditive;
};

// After dbLoad: the concrete objects in the world (not contained) with a
// position and a model, in ascending order; the mission's RENDPARAMS
// from mis. TRUE when there are any.
int StandInBuildObjects(ITagFile *mis);
void StandInFreeObjects(void);
int StandInObjectCount(void);
const sStandInObject *StandInObject(int i);

// The concrete objects' AnimLight values (68 bytes, native order:
// litprop.cpp), in ascending order; NULL past the end.
int StandInAnimLightCount(void);
const uchar *StandInAnimLight(int i, long *obj, ulong *size);

// RENDPARAMS (missrend.cpp sMissionRenderParams): the mission's ambient
// light, 0 when the block is missing.
float StandInMissionAmbient(void);

// The player start: the PlayerFactory link's source and its position;
// FALSE when there is none.
int StandInPlayerStart(long *obj, mxs_vector *pos, ushort *bank, ushort *pitch, ushort *heading);

#endif
