// Thief PPC: animlgt.c: animated lights.
//
// An animated light has its own lightmap on every polygon it reaches
// (PortalLightMap: one after the static map per bit of
// anim_light_bitmask, the bits naming the cell's anim_light_index_list).
// Its brightness moves between min and max by its mode; the renderer
// adds each map scaled by portal_anim_light_intensity (brightness / max
// * 255, compute_lightmap in portsurf.cpp) and rebuilds the surfaces
// whose lights changed (the cell's changed_anim_light_bitmask, draw_region
// 0x0054D360). The lighting compile stores which cells a light reaches
// (g_aAnimLightToCell, loaded with the world rep); AnimLightSetCellList
// (0x00401460), which builds that list when a light is lit in the
// editor, is not needed.

#include "animlgt.h"

#include "rand.h"
#include "wrdb.h"

uchar portal_anim_light_intensity[MAX_ANIM_LIGHTS];  // f_malloc(0x300) in AnimLightInit (0x00401380)
int g_iCurAnimLightToCell;
sAnimLightToCell g_aAnimLightToCell[MAX_ANIM_LIGHT_TO_CELL];

// Dromed.exe 0x00401370 (also clears num_lit, the editor's lighting list)
void AnimLightClear(void)
{
    g_iCurAnimLightToCell = 0;
}

// Dromed.exe 0x004013B0. set_object_light (objlight.c 0x00424A50) also
// sets light_data's brightness for the objects' lighting; the port's
// object lighting does not take animated lights yet.
void AnimLightFlagCells(sAnimLight *light)
{
    const sAnimLightToCell *pair;
    int i;

    if (light->light_data_index == -1)
        return;
    // A light with max 0 is an error in the original ("This animated
    // light has a maximum brightness of 0"), which divides by it anyway.
    portal_anim_light_intensity[light->light_data_index] =
        light->max_brightness == 0.0f ? 0 : (uchar)(long)(255.0 / light->max_brightness * light->brightness);
    pair = &g_aAnimLightToCell[light->first_light_to_cell];
    for (i = light->num_cells_reached; i > 0; --i, ++pair)
        if (pair->cell < wr_num_cells)
            wr_cell[pair->cell]->changed_anim_light_bitmask |= 1UL << (pair->pos_in_cell_palette & 31);
    light->refresh = FALSE;
}

// Dromed.exe 0x004015A0
int AnimLightUpdateTimer(sAnimLight *light, long time_change)
{
    long countdown;
    float old, b;
    int turned = FALSE;

    if (light->inactive)
        return FALSE;
    if (light->time_rising_ms < 5)
        light->time_rising_ms = 63;
    if (light->time_falling_ms < 5)
        light->time_falling_ms = 63;
    countdown = light->countdown_ms - time_change;
    // Each turn starts a period of the new direction's length (flicker:
    // 0.5 to 1.5 of it, at random).
    while (countdown < 0) {
        long period;

        turned = TRUE;
        light->is_rising ^= 1;
        if ((light->mode == ANIM_LIGHT_MODE_SMOOTH_BRIGHTEN && !light->is_rising) ||
            (light->mode == ANIM_LIGHT_MODE_SMOOTH_DIM && light->is_rising)) {
            light->inactive = TRUE;
            countdown = 0;
        }
        period = light->is_rising ? light->time_rising_ms : light->time_falling_ms;
        if (light->mode == ANIM_LIGHT_MODE_FLICKER)
            period = (long)(period * (Rand() * (1.0 / 32767.0) + 0.5));
        countdown += period;
    }
    light->countdown_ms = countdown;
    old = b = light->brightness;
    switch (light->mode) {
    case ANIM_LIGHT_MODE_FLIP:
    case ANIM_LIGHT_MODE_FLICKER:
        b = light->is_rising ? light->min_brightness : light->max_brightness;
        break;
    case ANIM_LIGHT_MODE_MAXIMUM:
        b = light->max_brightness;
        break;
    case ANIM_LIGHT_MODE_SMOOTH:
    case ANIM_LIGHT_MODE_SMOOTH_BRIGHTEN:
    case ANIM_LIGHT_MODE_SMOOTH_DIM:
        if (!light->is_rising)
            b = ((float)countdown / (float)light->time_falling_ms) * (light->max_brightness - light->min_brightness) +
                light->min_brightness;
        else
            b = (1.0f - (float)countdown / (float)light->time_rising_ms) *
                    (light->max_brightness - light->min_brightness) + light->min_brightness;
        break;
    case ANIM_LIGHT_MODE_RANDOM:
        if (turned)
            b = (float)(light->min_brightness +
                        Rand() * (double)(light->max_brightness - light->min_brightness) * (1.0 / 32767.0));
        break;
    case ANIM_LIGHT_MODE_MINIMUM:
        b = light->min_brightness;
        break;
    case ANIM_LIGHT_MODE_EXTINGUISH:
        b = 0.0f;
        break;
    case ANIM_LIGHT_MODE_RAND_COHERENT:
        if (turned) {
            float step = (float)((light->max_brightness - light->min_brightness) * 0.6 * (Rand() - 0x4000) *
                                 (1.0 / 32767.0));

            b = old + step;
            if ((b > light->max_brightness && step > 0.0f) || (b < light->min_brightness && step < 0.0f))
                b = (float)(old - step * 0.5);
        }
        break;
    }
    if (b == old)
        return turned;
    light->brightness = b;
    light->refresh = TRUE;
    return turned;
}
