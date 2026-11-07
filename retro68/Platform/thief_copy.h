#ifndef THIEF_COPY_H
#define THIEF_COPY_H

/* Fast copies of pixel rows between RAM buffers (not to screen memory:
   dcbz on cache-inhibited memory traps). On the G3 a plain memcpy first
   reads every destination cache line from RAM; dcbz claims the 32-byte
   line without reading it, and 8-byte FPU moves halve the load/store
   count. About twice memcpy's speed for the 1.5 MB screen copies. */

#include <stddef.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__POWERPC__) || defined(__ppc__) || defined(__powerpc__)
typedef double ThiefCopyDouble __attribute__((may_alias));

static inline void ThiefCopyPixels(void *to, const void *from, size_t bytes)
{
    unsigned char *t = (unsigned char *)to;
    const unsigned char *f = (const unsigned char *)from;

    if (bytes >= 64 && (((size_t)t ^ (size_t)f) & 7) == 0) {
        while (((size_t)t & 7) != 0) {
            *t++ = *f++;
            --bytes;
        }
        while (((size_t)t & 31) != 0) {
            *(ThiefCopyDouble *)t = *(const ThiefCopyDouble *)f;
            t += 8, f += 8, bytes -= 8;
        }
        while (bytes >= 32) {
            double a = ((const ThiefCopyDouble *)f)[0], b = ((const ThiefCopyDouble *)f)[1];
            double c = ((const ThiefCopyDouble *)f)[2], d = ((const ThiefCopyDouble *)f)[3];

            __asm__ volatile("dcbt 0,%0" : : "r"(f + 64));
            __asm__ volatile("dcbz 0,%0" : : "r"(t) : "memory");
            ((ThiefCopyDouble *)t)[0] = a;
            ((ThiefCopyDouble *)t)[1] = b;
            ((ThiefCopyDouble *)t)[2] = c;
            ((ThiefCopyDouble *)t)[3] = d;
            t += 32, f += 32, bytes -= 32;
        }
    }
    memcpy(t, f, bytes);
}
#else
static inline void ThiefCopyPixels(void *to, const void *from, size_t bytes)
{
    memcpy(to, from, bytes);
}
#endif

#ifdef __cplusplus
}
#endif

#endif
