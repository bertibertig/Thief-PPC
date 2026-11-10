// Thief PPC: pt_clut.c (portal): the colour lookup tables a cell is seen
// through.
#ifndef PT_CLUT_H
#define PT_CLUT_H

#include "lg.h"

// The cluts between the camera and a cell, nearest last: each link one
// or two clut ids (clut_id applied first), next the link before it.
struct ClutChain {
    ClutChain *next;
    uchar clut_id, clut_id2;
};

// The clut of each id (rows of g_tluc from 192 on, render.cpp), NULL for
// the others.
extern uchar *pt_clut_list[256];

// The 256-entry clut of a chain: a clut of pt_clut_list for a single id,
// else the ids composed in one of 4 cached tables.
uchar *pt_get_clut(ClutChain *cc);

#endif
