// Thief PPC: motion schemas (motion\motschem.cpp), read side.
//
// cMotionSchema::Load (Dromed.exe 0x005366C0): archetype s32, schema id
// s32, flags u32, time and distance modifiers f32, motion count u32, then
// the motions' indices in the motion set (u32 each).
// GetMotion (0x005365C0) returns the motion at an offset in that list (the
// original through its run handles, which the port does not need: motion
// set index and run handle are the same while every motion loads).

#include "motdb.h"

int MotionSchemaLoad(cMotionSchema *s, cBlockReader *r)
{
    int i, n;

    s->archIndex = r->S32();
    s->schemaID = r->S32();
    s->flags = r->U32();
    s->timeModifier = r->F32();
    s->distModifier = r->F32();
    n = (int)r->U32();
    s->numMotions = 0;
    s->motions = NULL;
    if (!r->ok || n < 0 || n > 65536)
        return FALSE;
    s->motions = (long *)f_malloc(sizeof(long) * (n ? n : 1));
    for (i = 0; i < n; ++i)
        s->motions[i] = r->S32();
    s->numMotions = n;
    return r->ok;
}

int MotionSchemaGetMotion(const cMotionSchema *schema, int offset)
{
    if (schema == NULL || offset < 0 || offset >= schema->numMotions)
        return -1;
    return (int)schema->motions[offset];
}
