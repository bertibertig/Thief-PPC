// Thief PPC: animlgt.c: animated lights (fixed position, changing
// brightness) and the cells they reach.
#ifndef ANIMLGT_H
#define ANIMLGT_H

#include "lg.h"

// animlgte.h
enum {
    ANIM_LIGHT_MODE_FLIP,            // between min and max
    ANIM_LIGHT_MODE_SMOOTH,          // slides between them
    ANIM_LIGHT_MODE_RANDOM,          // a random brightness every period
    ANIM_LIGHT_MODE_MINIMUM,
    ANIM_LIGHT_MODE_MAXIMUM,
    ANIM_LIGHT_MODE_EXTINGUISH,      // 0
    ANIM_LIGHT_MODE_SMOOTH_BRIGHTEN, // min to max, then stops
    ANIM_LIGHT_MODE_SMOOTH_DIM,      // max to min, then stops
    ANIM_LIGHT_MODE_RAND_COHERENT,   // random steps of limited size
    ANIM_LIGHT_MODE_FLICKER          // flips after random periods
};

// animlgts.h, 44 bytes on disk (inside P$AnimLight at +0x10).
struct sAnimLight {
    int refresh;                 // brightness changed: flag the cells
    ushort first_light_to_cell;  // into g_aAnimLightToCell
    ushort num_cells_reached;
    short light_data_index;      // into light_data, -1 when not lit
    short mode;
    long time_rising_ms;
    long time_falling_ms;
    float min_brightness;
    float max_brightness;
    float brightness;
    int is_rising;
    long countdown_ms;
    int inactive;                // stopped (smooth brighten/dim done)
};

#define MAX_ANIM_LIGHTS 0x300

// Per light (light_data index): its current brightness as a 0..255
// scale of its lightmaps (compute_lightmap).
extern uchar portal_anim_light_intensity[MAX_ANIM_LIGHTS];

void AnimLightClear(void);
// The light's intensity from its brightness, and the bit of every cell
// it reaches set in changed_anim_light_bitmask (their surfaces are
// rebuilt).
void AnimLightFlagCells(sAnimLight *light);
// Advances the timer by time_change ms and the brightness with it
// (refresh when it changed); TRUE when the timer turned around.
int AnimLightUpdateTimer(sAnimLight *light, long time_change);

#endif
