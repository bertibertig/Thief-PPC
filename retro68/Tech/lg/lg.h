// Thief PPC: the base header of the Looking Glass tech libraries
// (x:\prj\tech\libsrc\lg): integer types, the allocator hooks and the
// debug messages every library uses. Only what the reconstructed modules
// need so far; it grows with them.
#ifndef LG_H
#define LG_H

#include <stdlib.h>
#include <string.h>

#include "thief_platform.h"

typedef unsigned char uchar;
typedef unsigned short ushort;
typedef unsigned int uint;
typedef unsigned long ulong;

// lg's bool is one byte in C as well (C++ has its own).
#ifndef __cplusplus
typedef unsigned char bool;
#endif
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif

// x:\prj\tech\h\error.h: the tech libraries' result codes.
typedef short errtype;
#define OK ((errtype)0)
#define ERR_NULL ((errtype)5)
#define ERR_NOEFFECT ((errtype)6)
#define ERR_NOMEM ((errtype)7)
#define ERR_FOPEN ((errtype)8)

// lgalloc's malloc/free (function pointers at 0x00792900 / 0x00792908 in
// Dromed.exe, set to the CRT's). The C library's malloc is lgalloc in the
// port too (Dark/main.cpp, Tech/lgalloc).
#define f_malloc(size) malloc(size)
#define f_free(block) free(block)

#ifdef __cplusplus
extern "C" {
#endif

// lg\lgassert.cpp: an invalid state was detected (Tech/lg/lgassert.cpp).
void CriticalMsg(const char *text, const char *file, int line);
// lg\lglog.cpp: printf into one static 1 KB buffer (Tech/lg/lglog.cpp).
const char *LogFmt(const char *format, ...);

#ifdef __cplusplus
}
#endif

#define CriticalMsg1(text) CriticalMsg((text), __FILE__, __LINE__)

#endif
