// Thief PPC host test: the tag file reader (Tech/tagfile, Tech/cpptools
// hashset) and the world rep loader (Dark/wrloop, wrbsp, wrfunc) on every
// mission. Prints one summary per mission in the format of
// tests/host/wr_test_ref.py, which computes the same numbers with
// tools/tagfile.py and tools/wrread.py; the two outputs must be identical.
//
//   tools/host_run.sh --build-only
//   g++ -m32 -g -std=gnu++98 -iquote retro68/Tech/tagfile -iquote retro68/Tech/cpptools \
//       -iquote retro68/Tech/lg -iquote retro68/Dark -iquote retro68/Platform \
//       -idirafter retro68/Platform/win32-include tests/host/wr_test.cpp \
//       .host-out/obj/Tech_tagfile_tagfile.cpp.o .host-out/obj/Tech_tagfile_vernum.c.o \
//       .host-out/obj/Tech_cpptools_hashset.cpp.o .host-out/obj/Tech_lg_hashfns.cpp.o \
//       .host-out/obj/Tech_lg_lgassert.cpp.o .host-out/obj/Tech_lg_lglog.cpp.o \
//       .host-out/obj/Dark_wrloop.cpp.o .host-out/obj/Dark_wrbsp.cpp.o \
//       .host-out/obj/Dark_wrfunc.cpp.o .host-out/obj/Platform_win32_file.c.o \
//       .host-out/obj/Platform_win32_mapping.c.o .host-out/obj/Platform_thief_trace.c.o \
//       .host-out/obj/Platform_win32_ini.c.o .host-out/obj/Dark_animlgt.cpp.o \
//       .host-out/obj/Dark_medmotn.cpp.o -o .host-out/wr_test
//   cd $THIEF_INSTALL_DIR && THIEF_ROOT=. .host-out/wr_test miss*.mis > a.txt
//   python3 tests/host/wr_test_ref.py $THIEF_INSTALL_DIR/miss*.mis > b.txt; diff a.txt b.txt

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tagfile.h"
#include "wrdb.h"
#include "rand.h"

// The renderer's cell motion (portdraw.cpp) and the random numbers
// (rand.cpp) the cell motion and animated lights reset with.
PortalCellMotion portal_cell_motion[MAX_CELL_MOTION];
int Rand(void)
{
    return 0;
}

static char s_LastLog[512];

// The platform log (host.c / sdl.c in the game): the loader's summary
// line is printed by the test itself.
extern "C" void ThiefLog(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vsnprintf(s_LastLog, sizeof(s_LastLog), format, args);
    va_end(args);
}

extern "C" void ThiefLogAlways(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    printf("\n");
}

static const char *BaseName(const char *path)
{
    const char *slash = strrchr(path, '/');

    return slash ? slash + 1 : path;
}

// Every block opened, read to its end and closed again.
static int CheckBlocks(ITagFile *file, unsigned long *bytes)
{
    ITagFileIter *iter = file->Iterate();
    static char buffer[65536];
    int count = 0;

    *bytes = 0;
    for (iter->Start(); !iter->Done(); iter->Next()) {
        TagFileTag tag = *iter->Tag();
        VersionNum version = { 0x7FFF, 0 };
        ulong size = file->BlockSize(&tag), got = 0;
        long n;

        if (file->OpenBlock(&tag, &version) != 0) {
            printf("  %.12s: OpenBlock failed\n", tag.label);
            continue;
        }
        while ((n = file->Read(buffer, sizeof(buffer))) > 0)
            got += (ulong)n;
        if (got != size || file->TellFromEnd() != 0)
            printf("  %.12s: read %lu of %lu\n", tag.label, (unsigned long)got, (unsigned long)size);
        file->CloseBlock();
        *bytes += got;
        ++count;
    }
    iter->Release();
    return count;
}

// The PlayerFactory link's source and its P$Position (stand-in for the
// object system, as in Dark/Unported.cpp).
static int StartPosition(ITagFile *file, Location *loc)
{
    static const TagFileTag linkTag = { "L$PlayerFac" }, posTag = { "P$Position" };
    VersionNum version = { 0x7FFF, 0 };
    long source, obj, size;

    if (file->OpenBlock(&linkTag, &version) != 0)
        return 0;
    TagFileReadLE32(file);
    source = TagFileReadLE32(file);
    file->CloseBlock();
    version.major = 0x7FFF;
    if (file->OpenBlock(&posTag, &version) != 0)
        return 0;
    while (file->TellFromEnd() >= 8) {
        obj = TagFileReadLE32(file);
        size = TagFileReadLE32(file);
        if (obj == source) {
            loc->vec.x = TagFileReadFloat(file);
            loc->vec.y = TagFileReadFloat(file);
            loc->vec.z = TagFileReadFloat(file);
            loc->cell = -1;
            loc->hint = -1;
            file->CloseBlock();
            return 1;
        }
        file->Seek((ulong)size, kTagSeekFromHere);
    }
    file->CloseBlock();
    return 0;
}

int main(int argc, char **argv)
{
    int i, c, p;

    for (i = 1; i < argc; ++i) {
        ITagFile *file = TagFileOpen(argv[i], kTagOpenRead);
        unsigned long bytes, lightmapBytes = 0;
        int blocks, polys = 0, render = 0, portals = 0;
        double sum = 0;
        Location start;

        if (file == NULL) {
            printf("%s: cannot open\n", BaseName(argv[i]));
            continue;
        }
        blocks = CheckBlocks(file, &bytes);
        printf("%s: %d blocks, %lu bytes\n", BaseName(argv[i]), blocks, bytes);
        if (!WrLoadFromTagFile(file)) {
            printf("  WR not loaded\n");
            file->Release();
            continue;
        }
        printf("  %s\n", s_LastLog);
        for (c = 0; c < wr_num_cells; ++c) {
            const PortalCell *cell = wr_cell[c];

            polys += cell->num_polys;
            render += cell->num_render_polys;
            portals += cell->num_portal_polys;
            for (p = 0; p < cell->num_vertices; ++p)
                sum += (double)cell->vpool[p].x + (double)cell->vpool[p].y + (double)cell->vpool[p].z;
            for (p = 0; p < cell->num_render_polys; ++p) {
                const PortalLightMap *map = &cell->light_list[p];
                ulong mask = map->anim_light_bitmask, n = 1;

                for (; mask; mask >>= 1)
                    n += mask & 1;
                lightmapBytes += n * map->h * map->pitch;
            }
        }
        printf("  %d polygons (%d rendered, %d portals), lightmaps %lu bytes, vertex sum %.3f\n", polys, render,
               portals, lightmapBytes, sum);
        if (StartPosition(file, &start))
            printf("  start %.2f %.2f %.2f in cell %d\n", start.vec.x, start.vec.y, start.vec.z,
                   ComputeCellForLocation(&start));
        file->Release();
        FreeWR();
    }
    return 0;
}
