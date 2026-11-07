/* Thief PPC: the MSVC C runtime calls of the original that need the port's
 * Windows path mapping. The game opens its files with fopen and Windows
 * paths ("res\\intrface.crf"); here fopen is ThiefFOpen (win32_file.c),
 * which maps them below the application folder like CreateFileA. Include
 * after <stdio.h> in reconstructed files that open files. */
#ifndef THIEF_CRT_H
#define THIEF_CRT_H

#include <stdio.h>

#include "thief_platform.h"

#define fopen(path, mode) ThiefFOpen((path), (mode))

/* _filelength(_fileno(file)). */
static inline long ThiefFileLength(FILE *file)
{
    long position = ftell(file), length;

    fseek(file, 0, SEEK_END);
    length = ftell(file);
    fseek(file, position, SEEK_SET);
    return length;
}

#endif
