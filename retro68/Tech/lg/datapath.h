// Thief PPC: x:\prj\tech\libsrc\lg\datapath.cpp. A list of up to 16
// directories in which files are looked up ("a\;b\" or "a+b" in the
// config's *_path variables), the current directory first unless
// noCurrent is set.
#ifndef DATAPATH_H
#define DATAPATH_H

#include <stdio.h>

#include "lg.h"

#define NUM_DATAPATHS 16

typedef struct Datapath {
    uchar numDatapaths;           // valid entries in datapath
    uchar last;                   // entry of the last opened file + 1, 0 = current
    bool noCurrent;               // do not try the current directory
    char *datapath[NUM_DATAPATHS];  // f_malloc'ed, each ending in a separator
    int find_flags;
} Datapath;

#ifdef __cplusplus
extern "C" {
#endif

void DatapathFree(Datapath *pdp);
FILE *DatapathOpen(Datapath *pdp, const char *fname, const char *mode);
bool DatapathFind(Datapath *pdp, const char *fname, char *buff, int buflen);
bool DatapathAdd(Datapath *pdp, const char *paths);
bool DatapathAddDir(Datapath *pdp, const char *path);
const char *DatapathLastPath(Datapath *pdp);
void DatapathCopy(Datapath *pdpDst, const Datapath *pdpSrc);

#ifdef __cplusplus
}
#endif

#endif
