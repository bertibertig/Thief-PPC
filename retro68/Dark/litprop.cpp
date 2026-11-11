// Thief PPC: litprop.cpp (part): the lights of the AnimLight property.
//
// sAnimLightProp (68 bytes, native order from the property system):
// brightness f32, offset 3 f32
// (sLightPropCore), the sAnimLight (refresh u32, first_light_to_cell u16,
// num_cells_reached u16, light_data_index s16, mode s16, time_rising_ms
// s32, time_falling_ms s32, min, max, brightness f32, is_rising u32,
// countdown_ms s32, inactive u32), radius f32, notify_script s32. The
// original keeps them in the property system and walks it each frame;
// the port copies the concrete objects' values once into its own array. When a
// light with notify_script turns around, the original sends its object
// a "LightChange" script message; there are no scripts yet.

#include "litprop.h"

#include <string.h>

#include "animlgt.h"
#include "UnportedObjProps.h"

#define ANIMLIGHT_PROP_SIZE 68

struct sAnimLightProp {
    long obj;
    sAnimLight animation;
    long notify_script;
};

static sAnimLightProp *s_pLight;
static int s_nLights;

static ulong N32(const uchar *p)
{
    ulong u;

    memcpy(&u, p, 4);
    return u;
}

static ushort N16(const uchar *p)
{
    ushort u;

    memcpy(&u, p, 2);
    return u;
}

static float NFloat(const uchar *p)
{
    float f;

    memcpy(&f, p, 4);
    return f;
}

void AnimLightFreeMission(void)
{
    if (s_pLight)
        f_free(s_pLight);
    s_pLight = NULL;
    s_nLights = 0;
}

void AnimLightLoadMission(void)
{
    int n = StandInAnimLightCount(), i, active = 0;

    AnimLightFreeMission();
    memset(portal_anim_light_intensity, 0, sizeof(portal_anim_light_intensity));
    if (n == 0)
        return;
    s_pLight = (sAnimLightProp *)f_malloc(sizeof(sAnimLightProp) * n);
    for (i = 0; i < n; ++i) {
        long obj;
        ulong size;
        const uchar *d = StandInAnimLight(i, &obj, &size), *a = d + 16;
        sAnimLightProp *p = &s_pLight[s_nLights];

        if (d == NULL || size < ANIMLIGHT_PROP_SIZE)
            continue;
        p->obj = obj;
        p->animation.refresh = N32(a) != 0;
        p->animation.first_light_to_cell = N16(a + 4);
        p->animation.num_cells_reached = N16(a + 6);
        p->animation.light_data_index = (short)N16(a + 8);
        p->animation.mode = (short)N16(a + 10);
        p->animation.time_rising_ms = (long)N32(a + 12);
        p->animation.time_falling_ms = (long)N32(a + 16);
        p->animation.min_brightness = NFloat(a + 20);
        p->animation.max_brightness = NFloat(a + 24);
        p->animation.brightness = NFloat(a + 28);
        p->animation.is_rising = N32(a + 32) != 0;
        p->animation.countdown_ms = (long)N32(a + 36);
        p->animation.inactive = N32(a + 40) != 0;
        p->notify_script = (long)N32(d + 64);
        if (p->animation.light_data_index < 0 || p->animation.light_data_index >= MAX_ANIM_LIGHTS)
            p->animation.light_data_index = -1;
        active += p->animation.light_data_index != -1;
        ++s_nLights;
    }
    ObjAnimLightReset();
    ThiefLogAlways("animlight: %d animated lights (%d lit)", s_nLights, active);
}

void ObjAnimLightReset(void)
{
    int i;

    for (i = 0; i < s_nLights; ++i)
        AnimLightFlagCells(&s_pLight[i].animation);
}

void ObjAnimLightFrameUpdate(long ms)
{
    int i;

    for (i = 0; i < s_nLights; ++i) {
        sAnimLight *light = &s_pLight[i].animation;

        AnimLightUpdateTimer(light, ms);
        if (light->refresh)
            AnimLightFlagCells(light);
    }
}
