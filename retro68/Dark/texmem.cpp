// Thief PPC: the terrain textures of a mission (see texmem.h).
//
// texture_Load (texsave.cpp, Dromed.exe 0x00459640) reads the FAMILY and
// TXLIST chunks; familyDiskTexBlockLoad (family.c 0x00410250) loads each
// texture through the resource manager as fam\<family>\<name>, and the
// family's palette check (_fam_palette_check) wants every family in the
// game palette. The resource manager is not reconstructed: the files are
// read from fam.crf with the zip storage and the PCX reader. Each texture
// gets its family's "full" palette slot (its bitmap's align), not the
// palette in its own file; the 16-bit and Direct3D modes draw it with
// that palette (grd_ltab816_list[texture->align]), the 8-bit software
// mode, the port's, shows the texels as game palette indices
// (render.cpp). The mip levels are the port's own (2x2 box filter
// through the game palette's inverse); the original's mipmap.c builds
// them while loading as well.
//
// Water surfaces: the mission names the family "waterhw", which the
// Direct3D mode draws (opaque textures, blended with the water's alpha);
// the software modes take the same names from "water" (fam_name_examine_dir 0x004100E0 through
// family_reload_water 0x004108C0: same names, mostly index 0 there). An
// 8-bit image with an index 0 anywhere is transparent
// (cImageResource::LoadData 0x00642C70 sets BMF_TRANS) and keeps only
// its full size (create_mipmapped_texture 0x00420260).

#include "texmem.h"

#include <stdio.h>
#include <string.h>

#include "pcx.h"
#include "storezip.h"
#include "tagfile.h"

class cTexMem : public IResMemOverride {
public:
    long QueryInterface(const void *, void **object) { *object = this; return 0; }
    ulong AddRef() { return 1; }
    ulong Release() { return 1; }
    void *Alloc(ulong size) { return f_malloc(size); }
    void Free(void *block) { f_free(block); }
};

static cTexMem s_Mem;

#define MAX_TEXTURES 256

static grs_bitmap *s_apTexture[MAX_TEXTURES];
// The hardware renderer's version of a water texture (family waterhw).
static grs_bitmap *s_apTextureHw[MAX_TEXTURES];
static uchar s_abWater[MAX_TEXTURES];
static grs_bitmap *s_apSky[SKY_FACES];
static uchar s_aPalette[768];
static int s_bPalette;

struct sPaletteSlot {
    uchar colours[768];
    uchar *inverse;             // 32x32x32 RGB → nearest palette index
};

static sPaletteSlot s_aSlot[TEXMEM_MAX_SLOTS];
static int s_nSlots;

const uchar *TexmemPalette(void)
{
    return s_bPalette ? s_aPalette : NULL;
}

int TexmemSlotCount(void)
{
    return s_nSlots;
}

const uchar *TexmemSlotPalette(int slot)
{
    return slot >= 0 && slot < s_nSlots ? s_aSlot[slot].colours : NULL;
}

// Nearest palette entry for every 15-bit colour (index 0 left out: the
// textures' transparent/black entry).
static void BuildInverse(sPaletteSlot *slot)
{
    const uchar *pal = slot->colours;
    int r, g, b, i, best, bestDist, d, dr, dg, db;

    if (slot->inverse == NULL)
        slot->inverse = (uchar *)f_malloc(32 * 32 * 32);
    for (r = 0; r < 32; ++r)
        for (g = 0; g < 32; ++g)
            for (b = 0; b < 32; ++b) {
                best = 1;
                bestDist = 0x7FFFFFFF;
                for (i = 1; i < 256; ++i) {
                    dr = (r << 3 | r >> 2) - pal[i * 3];
                    dg = (g << 3 | g >> 2) - pal[i * 3 + 1];
                    db = (b << 3 | b >> 2) - pal[i * 3 + 2];
                    d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
                    if (d < bestDist) {
                        bestDist = d;
                        best = i;
                        if (d == 0)
                            break;
                    }
                }
                slot->inverse[(r << 10) | (g << 5) | b] = (uchar)best;
            }
}

// The slot of a palette, a new one when no slot has it (the last one when
// all are taken).
static int FindSlot(const uchar *colours)
{
    int i;

    for (i = 0; i < s_nSlots; ++i)
        if (memcmp(s_aSlot[i].colours, colours, 768) == 0)
            return i;
    if (s_nSlots == TEXMEM_MAX_SLOTS)
        return s_nSlots - 1;
    memcpy(s_aSlot[s_nSlots].colours, colours, 768);
    BuildInverse(&s_aSlot[s_nSlots]);
    return s_nSlots++;
}

// The palette of a PCX file in a folder of fam.crf, -1 when missing.
static int LoadSlot(cZipStorage *fam, const char *family, const char *name)
{
    IStore *store = fam->GetSubstorage(family, 0);
    IStoreStream *stream = store ? store->OpenStream(name, 0) : NULL;
    uchar *colours;
    int slot = -1;

    if (store)
        store->Release();
    if (stream == NULL)
        return -1;
    colours = (uchar *)ResPcxReadPalette(stream, &s_Mem);
    stream->Close();
    stream->Release();
    if (colours != NULL) {
        slot = FindSlot(colours);
        s_Mem.Free(colours);
    }
    return slot;
}

int TexmemLoadPalette(cZipStorage *pal)
{
    IStoreStream *stream = pal ? pal->OpenStream("DARKPAL.PCX", 0) : NULL;
    uchar *colours;
    DWORD start = GetTickCount();

    if (stream == NULL) {
        ThiefLogAlways("texmem: DARKPAL.PCX not in pal.crf");
        return FALSE;
    }
    colours = (uchar *)ResPcxReadPalette(stream, &s_Mem);
    stream->Close();
    stream->Release();
    if (colours == NULL)
        return FALSE;
    memcpy(s_aPalette, colours, 768);
    s_Mem.Free(colours);
    s_bPalette = TRUE;
    ThiefLogAlways("texmem: game palette in %lu ms", (unsigned long)(GetTickCount() - start));
    return TRUE;
}

static int Log2(int n)
{
    int l = 0;

    while ((1 << l) < n)
        ++l;
    return l;
}

// One block holds the grs_bitmap array (TEXMEM_MAX_MIPS + 1 entries, the
// last w == 0) and the texels of all levels, rows packed (row == w).
static grs_bitmap *MakeMips(const grs_bitmap *source, int slot)
{
    // The software renderer shows every texel as a game palette index
    // (render.cpp), so the levels are averaged in the game palette.
    int game = TexmemGameSlot();
    const uchar *pal = s_aSlot[game >= 0 ? game : slot].colours, *inverse = s_aSlot[game >= 0 ? game : slot].inverse;
    int w = source->w, h = source->h, levels = 1, i, x, y, size = 0, lw, lh;
    grs_bitmap *mips;
    uchar *bits;

    if (!(source->flags & BMF_TRANS))
        while (levels < TEXMEM_MAX_MIPS && (w >> levels) >= 4 && (h >> levels) >= 4)
            ++levels;
    for (i = 0; i < levels; ++i)
        size += (w >> i) * (h >> i);
    mips = (grs_bitmap *)f_malloc(sizeof(grs_bitmap) * (TEXMEM_MAX_MIPS + 1) + size);
    memset(mips, 0, sizeof(grs_bitmap) * (TEXMEM_MAX_MIPS + 1));
    bits = (uchar *)(mips + TEXMEM_MAX_MIPS + 1);
    for (y = 0; y < h; ++y)
        memcpy(bits + y * w, source->bits + y * source->row, (size_t)w);
    for (i = 0; i < levels; ++i) {
        lw = w >> i;
        lh = h >> i;
        mips[i].bits = bits;
        mips[i].type = BMT_FLAT8;
        mips[i].align = (uchar)slot;
        mips[i].flags = source->flags;
        mips[i].w = (short)lw;
        mips[i].h = (short)lh;
        mips[i].row = (ushort)lw;
        mips[i].wlog = (uchar)Log2(lw);
        mips[i].hlog = (uchar)Log2(lh);
        if (i + 1 < levels) {
            uchar *to = bits + lw * lh;

            for (y = 0; y < lh / 2; ++y)
                for (x = 0; x < lw / 2; ++x) {
                    const uchar *p = bits + y * 2 * lw + x * 2;
                    int c[4] = { p[0], p[1], p[lw], p[lw + 1] }, r = 0, g = 0, b = 0, k;

                    for (k = 0; k < 4; ++k) {
                        r += pal[c[k] * 3];
                        g += pal[c[k] * 3 + 1];
                        b += pal[c[k] * 3 + 2];
                    }
                    to[y * (lw / 2) + x] = inverse[(r >> 5) << 10 | (g >> 5) << 5 | b >> 5];
                }
            bits = to;
        }
    }
    return mips;
}

int TexmemGameSlot(void)
{
    static int slot = -1;

    if (!s_bPalette)
        return -1;
    if (slot < 0 || slot >= s_nSlots || memcmp(s_aSlot[slot].colours, s_aPalette, 768) != 0)
        slot = FindSlot(s_aPalette);
    return slot;
}

const uchar *TexmemSlotInverse(int slot)
{
    return slot >= 0 && slot < s_nSlots ? s_aSlot[slot].inverse : NULL;
}

grs_bitmap *TexmemMakeMips(const grs_bitmap *source, int slot)
{
    if (slot < 0 || slot >= s_nSlots || (source->w & (source->w - 1)) || (source->h & (source->h - 1)) ||
        source->w < 4 || source->h < 4)
        return NULL;
    return MakeMips(source, slot);
}

static grs_bitmap *LoadPcx(cZipStorage *fam, const char *family, const char *name, int slot)
{
    char path[64];
    IStore *store = fam->GetSubstorage(family, 0);
    IStoreStream *stream;
    grs_bitmap *bm, *mips;

    sprintf(path, "%s\\%s.pcx", family, name);
    if (store == NULL)
        return NULL;
    stream = store->OpenStream(path + strlen(family) + 1, 0);
    store->Release();
    if (stream == NULL)
        return NULL;
    bm = ResPcxReadImage(stream, &s_Mem);
    stream->Close();
    stream->Release();
    if (bm == NULL)
        return NULL;
    // The mappers wrap with masks: power-of-two sizes only.
    if ((bm->w & (bm->w - 1)) || (bm->h & (bm->h - 1)) || bm->w < 4 || bm->h < 4) {
        ThiefLogAlways("texmem: %s is %dx%d, not a power of two", path, bm->w, bm->h);
        s_Mem.Free(bm);
        return NULL;
    }
    if (bm->type == BMT_FLAT8 && memchr(bm->bits, 0, (size_t)bm->row * bm->h) != NULL)
        bm->flags |= BMF_TRANS;
    mips = MakeMips(bm, slot);
    s_Mem.Free(bm);
    return mips;
}

void TexmemFree(void)
{
    int i;

    for (i = 0; i < MAX_TEXTURES; ++i) {
        if (s_apTexture[i]) {
            f_free(s_apTexture[i]);
            s_apTexture[i] = NULL;
        }
        if (s_apTextureHw[i]) {
            f_free(s_apTextureHw[i]);
            s_apTextureHw[i] = NULL;
        }
        s_abWater[i] = FALSE;
    }
    for (i = 0; i < SKY_FACES; ++i)
        if (s_apSky[i]) {
            f_free(s_apSky[i]);
            s_apSky[i] = NULL;
        }
}

grs_bitmap *TexmemGet(int id)
{
    return id >= 0 && id < MAX_TEXTURES ? s_apTexture[id] : NULL;
}

grs_bitmap *TexmemGetHw(int id)
{
    if (id < 0 || id >= MAX_TEXTURES)
        return NULL;
    return s_apTextureHw[id] ? s_apTextureHw[id] : s_apTexture[id];
}

// family_texture_is_water
int TexmemIsWater(int id)
{
    return id >= 0 && id < MAX_TEXTURES && s_abWater[id];
}

grs_bitmap *TexmemSky(int face)
{
    return s_apSky[face];
}

// FAMILY (1.0): u32 size of each entry (24), u32 count, then the entries; the
// first is the sky's name (_fam_sky_name, "nsky" in miss1), the rest the
// families' names.
static void LoadSky(ITagFile *file, cZipStorage *fam)
{
    static const TagFileTag tag = { "FAMILY" };
    static const char faces[SKY_FACES] = { 'n', 'e', 's', 'w', 't', 'b' };
    TagVersion version = { 1, 0 };
    char sky[24], name[32];
    long count, size;
    int i, loaded = 0, slot;

    if (file->OpenBlock(&tag, &version) != 0)
        return;
    size = TagFileReadLE32(file);
    count = TagFileReadLE32(file);
    memset(sky, 0, sizeof(sky));
    if (count > 0 && size > 0)
        file->Read(sky, size < (long)sizeof(sky) - 1 ? (int)size : (int)sizeof(sky) - 1);
    file->CloseBlock();
    if (!sky[0])
        return;
    // _get_sky_palette: "<sky>p", else the family's "full".
    sprintf(name, "%sp.pcx", sky);
    if ((slot = LoadSlot(fam, "sky", name)) < 0 && (slot = LoadSlot(fam, "sky", "full.pcx")) < 0)
        return;
    for (i = 0; i < SKY_FACES; ++i) {
        sprintf(name, "%s%c", sky, faces[i]);
        if ((s_apSky[i] = LoadPcx(fam, "sky", name, slot)) != NULL)
            ++loaded;
    }
    ThiefLogAlways("texmem: sky %s, %d of 6 faces, palette slot %d", sky, loaded, slot);
}

// TXLIST (1.0): u32 block size, u32 texture count, u32 token count, the
// tokens (16 bytes each: path parts, "fam" first), then per texture 4
// token numbers (1-based, 0 ends) and a 16-byte name.
int TexmemLoadMission(ITagFile *file, cZipStorage *fam)
{
    static const TagFileTag tag = { "TXLIST" };
    TagVersion version = { 1, 0 };
    char (*tokens)[16], name[17], family[64], lastFamily[64] = "";
    uchar parts[4];
    long count, tokenCount;
    int i, j, loaded = 0, slot = -1;
    DWORD start = GetTickCount();

    TexmemFree();
    if (!s_bPalette || fam == NULL)
        return FALSE;
    if (file->OpenBlock(&tag, &version) != 0) {
        ThiefLogAlways("texmem: no TXLIST");
        return FALSE;
    }
    TagFileReadLE32(file);
    count = TagFileReadLE32(file);
    tokenCount = TagFileReadLE32(file);
    if (count < 0 || count > MAX_TEXTURES || tokenCount < 0 || tokenCount > 64) {
        file->CloseBlock();
        return FALSE;
    }
    tokens = (char (*)[16])f_malloc((size_t)(tokenCount + 1) * 16);
    for (i = 0; i < tokenCount; ++i)
        file->Read(tokens[i], 16);
    for (i = 0; i < count; ++i) {
        file->Read((char *)parts, 4);
        file->Read(name, 16);
        name[16] = 0;
        // fam\<family>[\<sub>]: the path after the leading "fam" token.
        family[0] = 0;
        for (j = 0; j < 4 && parts[j] != 0 && parts[j] <= tokenCount; ++j) {
            if (j == 0 && strcmp(tokens[parts[0] - 1], "fam") == 0)
                continue;
            if (family[0])
                strcat(family, "\\");
            strncat(family, tokens[parts[j] - 1], 16);
        }
        if (!family[0])
            continue;
        // Water: the hardware renderer draws the family "waterhw" as it
        // is, the software renderer the same names of "water".
        s_abWater[i] = FALSE;
        if (_stricmp(family, "waterhw") == 0) {
            int hwSlot = LoadSlot(fam, family, "full.pcx");

            if (hwSlot < 0)
                hwSlot = FindSlot(s_aPalette);
            s_apTextureHw[i] = LoadPcx(fam, family, name, hwSlot);
            s_abWater[i] = TRUE;
            strcpy(family, "water");
        }
        // texmemSetPalette(family, "full"): the family's palette.
        if (strcmp(family, lastFamily) != 0) {
            strcpy(lastFamily, family);
            slot = LoadSlot(fam, family, "full.pcx");
            if (slot < 0)
                slot = FindSlot(s_aPalette);
        }
        if ((s_apTexture[i] = LoadPcx(fam, family, name, slot)) != NULL)
            ++loaded;
        else
            ThiefLogAlways("texmem: texture %d %s\\%s missing", i, family, name);
    }
    f_free(tokens);
    file->CloseBlock();
    LoadSky(file, fam);
    ThiefLogAlways("texmem: %d of %ld textures, %d palettes in %lu ms", loaded, count, s_nSlots,
                   (unsigned long)(GetTickCount() - start));
    return TRUE;
}
