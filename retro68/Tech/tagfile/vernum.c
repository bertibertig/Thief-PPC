/* Thief PPC: x:\prj\tech\libsrc\tagfile\vernum.c. */

#include <stdio.h>

#include "lg.h"

struct VersionNum {
    int major;
    int minor;
};

/* Dromed.exe 0x00652A40 */
int VersionNumsCompare(const struct VersionNum *left, const struct VersionNum *right)
{
    int difference = left->major - right->major;

    if (difference == 0)
        difference = left->minor - right->minor;
    return difference;
}

/* Dromed.exe 0x00652A10 */
const char *VersionNum2String(const struct VersionNum *version)
{
    static char text[32];

    sprintf(text, "%d.%02d", version->major, version->minor);
    return text;
}
