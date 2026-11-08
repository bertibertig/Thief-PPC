#ifndef THIEF_PROF_H
#define THIEF_PROF_H

/* PPC-only frame profiler, taken over from JA2 PPC (ja2_prof.c). There is
   no original counterpart. Everything compiles to nothing unless
   THIEF_PROFILE is defined (cmake -DTHIEF_PROFILE=ON, Mac build only), so
   the zone calls stay in the code. A frame is the time between two
   pictures shown (sdl.c Present). Zones are inclusive: a nested zone's
   time also counts in its caller. Results: THIEFPROF.csv beside the app,
   read by tools/manaprof_report.py. */

#ifdef __cplusplus
extern "C" {
#endif

enum {
    THIEF_PROF_EVENTS,   /* SDL event pump (sdl.c) */
    THIEF_PROF_LOGIC,    /* free for game code */
    THIEF_PROF_AUDIO,    /* movie sound fed to the Sound Manager */
    THIEF_PROF_VIDEO,    /* movie YUV -> screen format */
    THIEF_PROF_RENDER,   /* scaling the picture into the window surface */
    THIEF_PROF_BLIT,     /* DirectDraw Blt/BltFast, 8-bit primary -> 16 bit (ddraw.cpp) */
    THIEF_PROF_PRESENT,  /* whole present: render + SDL update (CopyBits) */
    THIEF_PROF_DECODE,   /* Indeo 5, PCX/GIF, IMA ADPCM */
    THIEF_PROF_FILE,     /* data reads */
    THIEF_PROF_IDLE,     /* waiting for the next movie frame / timers */
    THIEF_PROF_MOVIE,    /* a whole movie frame */
    THIEF_PROF_POINTER,  /* software mouse pointer moved between pictures (sdl.c) */
    THIEF_PROF_PORTAL,   /* software portal renderer */
    THIEF_PROF_OBJECTS,  /* object rendering (md/mm) */
    THIEF_PROF_LGD3D,    /* hardware renderer: lgd3d RAVE calls */
    THIEF_PROF_YIELD,    /* WaitNextEvent that hands the CPU to other processes (SDL hook) */
    THIEF_PROF_ZONE_COUNT
};

#if defined(THIEF_PROFILE) && defined(macintosh)

void ThiefProfBegin(int zone);
void ThiefProfEnd(int zone);
void ThiefProfInit(unsigned long frameLimit, const char *label);
void ThiefProfShutdown(void);
void ThiefProfFrame(void);
void ThiefProfMark(const char *label);
int ThiefProfShouldQuit(void);

#define THIEF_PROF_BEGIN(zone) ThiefProfBegin(zone)
#define THIEF_PROF_END(zone) ThiefProfEnd(zone)
#define THIEF_PROF_MARK(label) ThiefProfMark(label)

#else

#define ThiefProfInit(frameLimit, label) ((void)0)
#define ThiefProfShutdown() ((void)0)
#define ThiefProfFrame() ((void)0)
#define ThiefProfShouldQuit() 0
#define THIEF_PROF_BEGIN(zone) ((void)0)
#define THIEF_PROF_END(zone) ((void)0)
#define THIEF_PROF_MARK(label) ((void)0)

#endif

#ifdef __cplusplus
}

/* C++: a zone for the rest of the scope. */
struct ThiefProfScope {
    int m_nZone;
    explicit ThiefProfScope(int zone) : m_nZone(zone) { THIEF_PROF_BEGIN(zone); }
    ~ThiefProfScope() { THIEF_PROF_END(m_nZone); }
};
#endif

#endif
