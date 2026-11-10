// Thief PPC: render\medmotn.c: medium motion, the water surfaces' moving
// textures.
#ifndef MEDMOTN_H
#define MEDMOTN_H

#include "wrdb.h"

// The change per second of portal_cell_motion's entry of the same index.
struct sMedMoCellMotion {
    mxs_vector center_change;
    ushort angle_change;       // mxs_ang per second, signed
};
extern sMedMoCellMotion g_aMedMoCellMotion[MAX_CELL_MOTION];

// Each frame (portal_anim_medium_callback): every motion from 1 on that
// is in motion moves by its change times the frame's time.
void MedMoUpdateCellMotion(long frame_time_ms);

#endif
