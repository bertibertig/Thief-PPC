// Thief PPC: x:\prj\tech\libsrc\config\cfg.c.

#include "cfg.h"

// Dromed.exe 0x005F1D70
static uint real_simple_readfunc(char *var)
{
    return 0xFFFFFFFEU;
}

// Dromed.exe 0x005F1D80
errtype config_load(const char *filename)
{
    return config_read_file(filename, real_simple_readfunc);
}
