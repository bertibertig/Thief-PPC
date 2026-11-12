#ifndef THIEF_PLATFORM_H
#define THIEF_PLATFORM_H

/* Thief PPC: port helpers shared by the platform layer and the
 * reconstructed game code: the debug log, little-endian field access for
 * on-disk formats, the MSVC runtime functions whose exact behaviour the
 * game depends on, and the shell entry points (sdl.c on the Mac, host.c
 * on the Linux host build). */

#include <stdio.h>
#include <stddef.h>

#include "win32.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ThiefPPC-Debug.log next to the application (stderr on the host). Only
   written in THIEF_DEBUG_BUILD builds, except ThiefLogAlways. */
void ThiefLog(const char *format, ...);
void ThiefLogAlways(const char *format, ...);

/* Raw memory for the bottom of lgalloc's chain (thief_mem.c): NewPtr
   blocks on the Mac, the C library's on the host. */
void *ThiefSysAlloc(unsigned long size);
void *ThiefSysRealloc(void *block, unsigned long size);
void ThiefSysFree(void *block);
unsigned long ThiefSysSize(void *block);

/* The MSVC CRT's qsort (msvc_qsort.c): the same order of equal elements
   as the original, for sorts where that order matters. */
void MsvcQSort(void *base, size_t num, size_t width, int (*compare)(const void *, const void *));

/* Little-endian fields of the game's data files and save games. */
static inline unsigned short ThiefReadLE16(const void *source)
{
    const unsigned char *bytes = (const unsigned char *)source;

    return (unsigned short)(bytes[0] | (bytes[1] << 8));
}

static inline unsigned int ThiefReadLE32(const void *source)
{
    const unsigned char *bytes = (const unsigned char *)source;

    return (unsigned int)bytes[0] | ((unsigned int)bytes[1] << 8) |
           ((unsigned int)bytes[2] << 16) | ((unsigned int)bytes[3] << 24);
}

static inline void ThiefWriteLE16(void *destination, unsigned short value)
{
    unsigned char *bytes = (unsigned char *)destination;

    bytes[0] = (unsigned char)value;
    bytes[1] = (unsigned char)(value >> 8);
}

static inline void ThiefWriteLE32(void *destination, unsigned int value)
{
    unsigned char *bytes = (unsigned char *)destination;

    bytes[0] = (unsigned char)value;
    bytes[1] = (unsigned char)(value >> 8);
    bytes[2] = (unsigned char)(value >> 16);
    bytes[3] = (unsigned char)(value >> 24);
}

/* MSVC 6 runtime rand() (LCG, RAND_MAX 0x7fff) and qsort() (not stable;
   equal keys must end up in the order Windows produced). */
int ThiefRand(void);
void ThiefSrand(unsigned int seed);
void ThiefQsort(void *base, size_t count, size_t width,
               int (*compare)(const void *, const void *));

/* fopen with a Windows path, mapped like CreateFileA. */
FILE *ThiefFOpen(const char *windowsPath, const char *mode);
/* Size of the file at a Windows path, -1 when it does not exist (the
   game's _access/_stat checks). */
long ThiefFileSize(const char *windowsPath);

/* Audio teardown for the shell's shutdown (dsound.cpp): Sound
   Manager channels must not outlive the application. */
void ThiefDSoundShutdown(void);

/* The switches GetCommandLineA returns after "THIEF.EXE" (win32_file.c). */
void ThiefSetCommandLine(const char *arguments);

/* CloseHandle on a file mapping (win32_mapping.c); 0 if it is none. */
int ThiefCloseMapping(void *handle);

/* Shell (sdl.c / host.c). */
int ThiefPlatformInitialize(void);
void ThiefPlatformShutdown(void);
/* The hardware renderer (lgd3d on RAVE) shows its frames itself, past the
   primary surface. ThiefShellWantsPicture: the shell needs the next
   picture in the primary surface as well (a screenshot waits);
   ThiefShellHardwareFrame: a frame was shown without it. */
int ThiefShellWantsPicture(void);
void ThiefShellHardwareFrame(void);
/* Game picture coordinates to window coordinates (the autotest's mouse). */
void ThiefShellGameToWindow(int *x, int *y);

/* The software mouse pointer (cursor.c): the game's Windows cursor drawn
   into the picture while it is presented, then taken out again. */
int ThiefCursorVisible(void);
/* 1 once after the shape or the visibility changed. */
int ThiefCursorTakeChange(void);
/* The square the pointer covers with its hot spot at x, y (clipped). */
int ThiefCursorBounds(int x, int y, int width, int height, RECT *area);
int ThiefCursorDraw(unsigned short *pixels, unsigned int pitch, int width, int height, int x, int y,
                 RECT *area);
void ThiefCursorUndraw(unsigned short *pixels, unsigned int pitch);

#ifdef __cplusplus
}
#endif

#endif
