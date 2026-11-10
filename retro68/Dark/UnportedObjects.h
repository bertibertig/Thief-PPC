// Thief PPC: stand-in for the object system (UnportedObjects.cpp): the
// objects of a mission that the renderer draws, with the properties it
// needs, inherited from their archetypes.
#ifndef UNPORTEDOBJECTS_H
#define UNPORTEDOBJECTS_H

#include "wrdb.h"

struct ITagFile;

// rendprop.h kRenderXxx
enum { kRenderNormally, kRenderNotAtAll, kRenderUnlit, kRenderEditorOnly };

struct sStandInObject {
    long obj;
    mxs_vector pos;
    ushort bank, pitch, heading;   // 65536 = 360 degrees
    mxs_vector scale;              // P$Scale, (1, 1, 1) when not set
    char model[16];                // P$ModelName
    int renderType;                // P$RenderTyp
    float selfIllum;               // P$SelfIllum, 1 when not set
    int hasExtraLight;             // P$ExtraLigh
    float extraLight;
    int extraAdditive;
};

// The concrete objects with a position and a model in gam (the game's
// archetypes, dark.gam) and mis (the mission); TRUE when the property
// tables were there.
int StandInLoadObjects(ITagFile *gam, ITagFile *mis);
void StandInFreeObjects(void);
int StandInObjectCount(void);
const sStandInObject *StandInObject(int i);

// The mission's P$AnimLight entries: object, size and data (NULL past
// the end).
int StandInAnimLightCount(void);
const uchar *StandInAnimLight(int i, long *obj, ulong *size);

// RENDPARAMS (missrend.cpp sMissionRenderParams): the mission's ambient
// light, 0 when the block is missing.
float StandInMissionAmbient(void);

#endif
