// Thief PPC: h2ocolor.cpp (part): the colours of the 4 water banks.
#ifndef H2OCOLOR_H
#define H2OCOLOR_H

#include "lg.h"

// The bank's colour, 3 bytes r, g, b (banks outside 0..3 give bank 0).
const uchar *GetWaterColorForBank(int bank);

#endif
