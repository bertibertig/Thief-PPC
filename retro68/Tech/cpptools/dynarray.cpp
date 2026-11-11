// Thief PPC: x:\prj\tech\libsrc\cpptools\dynarray.cpp.

#include "dynarray.h"

// Dromed.exe 0x005D5610
int cDABaseSrvFns::DoResize(void **items, uint size, uint count)
{
    void *block;

    if (count == 0) {
        if (*items != NULL) {
            free(*items);
            *items = NULL;
        }
        return TRUE;
    }
    if (*items == NULL)
        block = malloc(count * size);
    else
        block = realloc(*items, count * size);
    if (block != NULL) {
        *items = block;
        return TRUE;
    }
    CriticalMsg("Dynamic array resize failed", "x:\\prj\\tech\\libsrc\\cpptools\\dynarray.cpp", 0x5D);
    return FALSE;
}
