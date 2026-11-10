// Thief PPC: h2ocolor.cpp (part): the colours of the 4 water banks.
//
// cWaterBanks::Reset (Dromed.exe 0x00418910) sets every bank to the
// default colour (sWaterRGBA::gDefaults, 0x007B3E88: r 40, g 50, b 10,
// alpha 0.35, unless config blend_rgb / water_alpha say otherwise); the
// WaterColor property that changes a bank (WaterColorPropInit
// 0x004189E0) is not reconstructed yet, so the banks keep the default.

#include "h2ocolor.h"

static const uchar s_aDefault[3] = { 40, 50, 10 };

// Dromed.exe 0x004189C0
const uchar *GetWaterColorForBank(int bank)
{
    (void)bank;
    return s_aDefault;
}
