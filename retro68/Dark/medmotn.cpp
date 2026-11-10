// Thief PPC: render\medmotn.c (see medmotn.h).
//
// MedMoUpdateCellMotion (Dromed.exe 0x0041FAC0) moves each centre by its
// change times the frame's time in seconds (ms * 0.001) and turns the
// angle (truncated to an mxs_ang). A surface that does not turn keeps
// each coordinate of its centre within -63..63: past that the integer
// part is masked with 63 and the fraction kept, which leaves the texture
// where it was (it repeats every 8 units along the axes) and keeps the
// precision of a river that flows for ever.

#include "medmotn.h"

sMedMoCellMotion g_aMedMoCellMotion[MAX_CELL_MOTION];  // Dromed.exe 0x00FE89C0

#define TRUNCATE_BITMASK 63

static float Truncate(float v)
{
    int i;

    if (v >= -TRUNCATE_BITMASK && v <= TRUNCATE_BITMASK)
        return v;
    i = (int)v;
    return (float)(i & TRUNCATE_BITMASK) + (v - (float)i);
}

// Dromed.exe 0x0041FAC0
void MedMoUpdateCellMotion(long frame_time_ms)
{
    float frame_time = (float)frame_time_ms * 0.001f;
    int i;

    for (i = 1; i < MAX_CELL_MOTION; ++i) {
        PortalCellMotion *m = &portal_cell_motion[i];
        const sMedMoCellMotion *c = &g_aMedMoCellMotion[i];

        if (!m->in_motion)
            continue;
        m->center.x += c->center_change.x * frame_time;
        m->center.y += c->center_change.y * frame_time;
        m->center.z += c->center_change.z * frame_time;
        m->angle = (ushort)(long)((float)m->angle + (float)(short)c->angle_change * frame_time);
        if (m->angle == 0 && c->angle_change == 0) {
            m->center.x = Truncate(m->center.x);
            m->center.y = Truncate(m->center.y);
            m->center.z = Truncate(m->center.z);
        }
    }
}
