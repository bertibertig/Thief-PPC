// Thief PPC: x:\prj\tech\libsrc\config\cfg.h, the simple config API.
#ifndef CFG_H
#define CFG_H

#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

// Reads every variable of filename with priority 0xFFFFFFFE.
errtype config_load(const char *filename);

#ifdef __cplusplus
}
#endif

#endif
