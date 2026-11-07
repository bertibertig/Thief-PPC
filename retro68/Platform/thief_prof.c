/* Thief PPC: the frame profiler (see thief_prof.h), taken over from JA2
   PPC's ja2_prof.c with Mana's zones; a frame ends at every picture
   shown instead of at the end of a main-loop iteration. */

#include "thief_prof.h"

#if defined(THIEF_PROFILE) && defined(macintosh)

#include "thief_platform.h"

#include <Gestalt.h>
#include <Memory.h>
#include <Timer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Timing uses the PowerPC time base (mftb), which costs a few cycles and
   does not trap into the Toolbox. Its frequency is bus-dependent, so it is
   calibrated once against Microseconds(). The 601 has no time base; it
   falls back to Microseconds() for every sample. */

#define THIEF_PROF_COLUMNS (THIEF_PROF_ZONE_COUNT + 1)
#define THIEF_PROF_FRAME_COLUMN THIEF_PROF_ZONE_COUNT
#define THIEF_PROF_HISTORY 16384
#define THIEF_PROF_BUCKET_US 250
#define THIEF_PROF_BUCKETS 400
#define THIEF_PROF_MARKERS 64
#define THIEF_PROF_MEMORY_INTERVAL 30
#define THIEF_PROF_CALIBRATION_US 200000UL

typedef unsigned long long ThiefProfTicks;

typedef struct {
    unsigned long frames;
    unsigned long calls;
    ThiefProfTicks sumUs;
    unsigned long maxUs;
    unsigned long buckets[THIEF_PROF_BUCKETS + 1];
} ThiefProfStats;

typedef struct {
    unsigned long frame;
    char label[32];
} ThiefProfMarker;

static const char *gZoneNames[THIEF_PROF_COLUMNS] = {
    "events", "logic", "audio", "video", "render", "blit", "present",
    "decode", "file", "idle", "movie", "pointer", "portal", "objects",
    "lgd3d", "yield", "frame"
};

static int gProfActive;
static int gProfUseTimeBase;
static unsigned long gProfTimeBaseHz;
static ThiefProfTicks gProfUsScale; /* microseconds per tick, 16.16 */
static ThiefProfTicks gProfFrameStart;
static ThiefProfTicks gProfZoneStart[THIEF_PROF_ZONE_COUNT];
static short gProfZoneDepth[THIEF_PROF_ZONE_COUNT];
static ThiefProfTicks gProfZoneTicks[THIEF_PROF_ZONE_COUNT];
static unsigned long gProfZoneCalls[THIEF_PROF_ZONE_COUNT];
static unsigned long gProfFrameCount;
static unsigned long gProfFrameLimit;
static unsigned long *gProfHistory;
static unsigned long *gProfHistoryFreeKB;
static ThiefProfStats *gProfStats;
static ThiefProfMarker gProfMarkers[THIEF_PROF_MARKERS];
static short gProfMarkerCount;
static unsigned long gProfFreeKB;
static unsigned long gProfMinFreeKB = 0xffffffffUL;
static char gProfLabel[32];

static ThiefProfTicks ReadMicroseconds(void)
{
    UnsignedWide now;

    Microseconds(&now);
    return ((ThiefProfTicks)now.hi << 32) | now.lo;
}

static ThiefProfTicks ReadTimeBase(void)
{
    unsigned long upper;
    unsigned long lower;
    unsigned long upperCheck;

    do {
        __asm__ volatile("mftbu %0" : "=r"(upper));
        __asm__ volatile("mftb %0" : "=r"(lower));
        __asm__ volatile("mftbu %0" : "=r"(upperCheck));
    } while (upper != upperCheck);
    return ((ThiefProfTicks)upper << 32) | lower;
}

static ThiefProfTicks ReadTicks(void)
{
    return gProfUseTimeBase ? ReadTimeBase() : ReadMicroseconds();
}

static unsigned long TicksToUs(ThiefProfTicks ticks)
{
    return (unsigned long)((ticks * gProfUsScale) >> 16);
}

static void CalibrateTimeBase(void)
{
    long cpuType = 0;
    ThiefProfTicks startUs;
    ThiefProfTicks endUs;
    ThiefProfTicks startTb;
    ThiefProfTicks endTb;

    if (Gestalt(gestaltNativeCPUtype, &cpuType) == noErr &&
        cpuType == gestaltCPU601) {
        gProfUseTimeBase = 0;
        gProfTimeBaseHz = 1000000UL;
        gProfUsScale = 1ULL << 16;
        ThiefLog("Profiler: PPC 601 detected; using Microseconds()");
        return;
    }
    startUs = ReadMicroseconds();
    startTb = ReadTimeBase();
    do {
        endUs = ReadMicroseconds();
    } while (endUs - startUs < THIEF_PROF_CALIBRATION_US);
    endTb = ReadTimeBase();
    gProfTimeBaseHz = (unsigned long)(((endTb - startTb) * 1000000ULL) /
                                      (endUs - startUs));
    gProfUseTimeBase = gProfTimeBaseHz != 0;
    if (!gProfUseTimeBase) {
        gProfTimeBaseHz = 1000000UL;
    }
    gProfUsScale = (1000000ULL << 16) / gProfTimeBaseHz;
    ThiefLog("Profiler: cpu=0x%lx timebase=%lu Hz", cpuType, gProfTimeBaseHz);
}

static void SampleFreeMemory(void)
{
    gProfFreeKB = (unsigned long)FreeMem() / 1024UL;
    if (gProfFreeKB < gProfMinFreeKB) {
        gProfMinFreeKB = gProfFreeKB;
    }
}

void ThiefProfInit(unsigned long frameLimit, const char *label)
{
    gProfHistory = (unsigned long *)calloc(
        (size_t)THIEF_PROF_HISTORY * THIEF_PROF_COLUMNS, sizeof(unsigned long));
    gProfHistoryFreeKB = (unsigned long *)calloc(THIEF_PROF_HISTORY,
                                                 sizeof(unsigned long));
    gProfStats = (ThiefProfStats *)calloc(THIEF_PROF_COLUMNS, sizeof(ThiefProfStats));
    if (gProfHistory == NULL || gProfHistoryFreeKB == NULL || gProfStats == NULL) {
        ThiefLog("Profiler: allocation failed; profiling disabled");
        free(gProfHistory);
        free(gProfHistoryFreeKB);
        free(gProfStats);
        gProfHistory = NULL;
        gProfHistoryFreeKB = NULL;
        gProfStats = NULL;
        return;
    }
    CalibrateTimeBase();
    gProfFrameLimit = frameLimit;
    strncpy(gProfLabel, label, sizeof(gProfLabel) - 1);
    gProfLabel[sizeof(gProfLabel) - 1] = 0;
    SampleFreeMemory();
    gProfActive = 1;
    gProfFrameStart = ReadTicks();
    ThiefLog("Profiler: active label=%s frames=%lu", gProfLabel, gProfFrameLimit);
}

void ThiefProfBegin(int zone)
{
    if (!gProfActive || zone < 0 || zone >= THIEF_PROF_ZONE_COUNT) {
        return;
    }
    if (gProfZoneDepth[zone]++ == 0) {
        gProfZoneStart[zone] = ReadTicks();
    }
    ++gProfZoneCalls[zone];
}

void ThiefProfEnd(int zone)
{
    if (!gProfActive || zone < 0 || zone >= THIEF_PROF_ZONE_COUNT ||
        gProfZoneDepth[zone] == 0) {
        return;
    }
    if (--gProfZoneDepth[zone] == 0) {
        gProfZoneTicks[zone] += ReadTicks() - gProfZoneStart[zone];
    }
}

static void AddSample(int column, unsigned long us, unsigned long calls)
{
    ThiefProfStats *stats = &gProfStats[column];
    unsigned long bucket = us / THIEF_PROF_BUCKET_US;

    if (calls == 0) {
        return;
    }
    ++stats->frames;
    stats->calls += calls;
    stats->sumUs += us;
    if (us > stats->maxUs) {
        stats->maxUs = us;
    }
    if (bucket > THIEF_PROF_BUCKETS) {
        bucket = THIEF_PROF_BUCKETS;
    }
    ++stats->buckets[bucket];
}

/* Ends the current frame and starts the next (at every picture shown). */
void ThiefProfFrame(void)
{
    ThiefProfTicks now;

    unsigned long *row;
    unsigned long frameUs;
    int zone;

    if (!gProfActive) {
        return;
    }
    now = ReadTicks();
    frameUs = TicksToUs(now - gProfFrameStart);
    gProfFrameStart = now;
    if (gProfFrameCount % THIEF_PROF_MEMORY_INTERVAL == 0) {
        SampleFreeMemory();
    }
    row = &gProfHistory[(gProfFrameCount % THIEF_PROF_HISTORY) * THIEF_PROF_COLUMNS];
    for (zone = 0; zone < THIEF_PROF_ZONE_COUNT; ++zone) {
        unsigned long us = TicksToUs(gProfZoneTicks[zone]);
        row[zone] = us;
        AddSample(zone, us, gProfZoneCalls[zone]);
        gProfZoneTicks[zone] = 0;
        gProfZoneCalls[zone] = 0;
    }
    row[THIEF_PROF_FRAME_COLUMN] = frameUs;
    AddSample(THIEF_PROF_FRAME_COLUMN, frameUs, 1);
    gProfHistoryFreeKB[gProfFrameCount % THIEF_PROF_HISTORY] = gProfFreeKB;
    ++gProfFrameCount;
}

void ThiefProfMark(const char *label)
{
    ThiefProfMarker *marker;

    if (!gProfActive || gProfMarkerCount >= THIEF_PROF_MARKERS) {
        return;
    }
    marker = &gProfMarkers[gProfMarkerCount++];
    marker->frame = gProfFrameCount;
    strncpy(marker->label, label, sizeof(marker->label) - 1);
    marker->label[sizeof(marker->label) - 1] = 0;
}

int ThiefProfShouldQuit(void)
{
    return gProfActive && gProfFrameLimit != 0 &&
           gProfFrameCount >= gProfFrameLimit;
}

static unsigned long Percentile(const ThiefProfStats *stats, unsigned long permille)
{
    unsigned long target;
    unsigned long seen = 0;
    int bucket;

    if (stats->frames == 0) {
        return 0;
    }
    target = (stats->frames * permille + 999) / 1000;
    for (bucket = 0; bucket <= THIEF_PROF_BUCKETS; ++bucket) {
        seen += stats->buckets[bucket];
        if (seen >= target) {
            /* Report the upper edge of the bucket; the overflow bucket
               reports the observed maximum. */
            if (bucket == THIEF_PROF_BUCKETS) {
                return stats->maxUs;
            }
            return (unsigned long)(bucket + 1) * THIEF_PROF_BUCKET_US;
        }
    }
    return stats->maxUs;
}

static FILE *OpenProfileFile(void)
{
    FILE *file = fopen("THIEFPROF.csv", "w");

    if (file == NULL) {
        file = fopen(":THIEFPROF.csv", "w");
    }
    return file;
}

void ThiefProfShutdown(void)
{
    FILE *file;
    unsigned long first;
    unsigned long index;
    int column;

    if (!gProfActive) {
        return;
    }
    gProfActive = 0;
    file = OpenProfileFile();
    if (file == NULL) {
        ThiefLog("Profiler: cannot write THIEFPROF.csv");
    } else {
        fprintf(file, "meta,version,1\n");
        fprintf(file, "meta,label,%s\n", gProfLabel);
        fprintf(file, "meta,timebase_hz,%lu\n", gProfTimeBaseHz);
        fprintf(file, "meta,uses_timebase,%d\n", gProfUseTimeBase);
        fprintf(file, "meta,frames,%lu\n", gProfFrameCount);
        fprintf(file, "meta,min_free_kb,%lu\n", gProfMinFreeKB);
        fprintf(file, "summary,zone,frames,calls,mean_us,p50_us,p95_us,p99_us,max_us\n");
        for (column = 0; column < THIEF_PROF_COLUMNS; ++column) {
            const ThiefProfStats *stats = &gProfStats[column];
            fprintf(file, "summary,%s,%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",
                    gZoneNames[column], stats->frames, stats->calls,
                    stats->frames ? (unsigned long)(stats->sumUs / stats->frames) : 0,
                    Percentile(stats, 500), Percentile(stats, 950),
                    Percentile(stats, 990), stats->maxUs);
        }
        for (index = 0; index < (unsigned long)gProfMarkerCount; ++index) {
            fprintf(file, "marker,%lu,%s\n", gProfMarkers[index].frame,
                    gProfMarkers[index].label);
        }
        fprintf(file, "frame,index,free_kb");
        for (column = 0; column < THIEF_PROF_COLUMNS; ++column) {
            fprintf(file, ",%s_us", gZoneNames[column]);
        }
        fprintf(file, "\n");
        first = gProfFrameCount > THIEF_PROF_HISTORY ?
                gProfFrameCount - THIEF_PROF_HISTORY : 0;
        for (index = first; index < gProfFrameCount; ++index) {
            const unsigned long *row =
                &gProfHistory[(index % THIEF_PROF_HISTORY) * THIEF_PROF_COLUMNS];
            fprintf(file, "frame,%lu,%lu", index,
                    gProfHistoryFreeKB[index % THIEF_PROF_HISTORY]);
            for (column = 0; column < THIEF_PROF_COLUMNS; ++column) {
                fprintf(file, ",%lu", row[column]);
            }
            fprintf(file, "\n");
        }
        fclose(file);
        ThiefLog("Profiler: wrote THIEFPROF.csv frames=%lu", gProfFrameCount);
    }
    free(gProfHistory);
    free(gProfHistoryFreeKB);
    free(gProfStats);
    gProfHistory = NULL;
    gProfHistoryFreeKB = NULL;
    gProfStats = NULL;
}

#endif
