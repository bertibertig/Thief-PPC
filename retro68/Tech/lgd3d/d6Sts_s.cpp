// Thief PPC: lgd3d's render states and textures
// (x:\prj\tech\libsrc\lgd3d\d6Sts_s.cpp, texmgr.cpp).
//
// cD6States keeps the Direct3D render states (z, alpha blending, the
// blend factors, fog, the current texture) and is the texture manager's
// driver: load_texture (0x0061F660) creates a texture surface in the
// bitmap's format, 8-bit palettized with the palette of the bitmap's
// slot (SetTexturePalette 0x00621D90) or converted to 15/16 bits, a
// transparent bitmap with a colour key or an alpha format. The port maps
// the states onto RAVE tags:
//
//   order      the engine queues triangles, and a changed blend mode
//              reaches the ones still queued: QAFlush before each change
//              (D6StatesApply).
//   z          one tag, kQATag_ZFunction: True (always drawn, z written)
//              without the compare, LE with it, None with neither. The
//              ATI engine has no kQATag_ZBufferMask, so "compare, no
//              write" (the lightmap pass, blended polygons) writes too:
//              the same z again for the lightmaps.
//   blending   kQABlend_PreMultiply with alpha 1 while off (opaque),
//              kQABlend_Interpolate for lgd3d_set_blend's default factors
//              SRCALPHA/INVSRCALPHA (ResetDefaultAlphaModulate
//              0x006205B0) and for textures with transparent texels,
//              kQABlend_OpenGL with the factors of lgd3d_blend_multiply.
//   textures   an opaque 8-bit bitmap is a CL8 texture bound to its
//              slot's colour table (m0.3: the Rage LT Pro takes them); a
//              transparent one (BMF_TRANS, index 0) becomes ARGB 1:5:5:5,
//              the engine has neither colour key nor alpha test. With
//              an alpha palette set and blending on (the water surfaces)
//              an 8-bit bitmap becomes ARGB 4:4:4:4 through that palette.
//
// The texture manager here is the port's own: a bitmap is uploaded when
// first set and stays until unloaded or until the engine runs out of
// texture memory, when the textures unused for longest go first.

#include "d6_.h"

#include <stdlib.h>
#include <string.h>

#include "thief_platform.h"

#define GL_ZERO 0
#define GL_ONE 1
#define GL_SRC_COLOR 0x0300
#define GL_DST_COLOR 0x0306

#define MAX_SLOTS 16
#define TABLE_SIZE 4096                 // power of two
#define TOMBSTONE ((grs_bitmap *)1)

struct sTexture {
    grs_bitmap *bm;
    TQATexture *texture;
    int frame;
    long bytes;
    uchar slot, alpha, palettized;
    const ushort *alphaPal;     // uploaded through this alpha palette
};

struct sPalSlot {
    uchar pal[768];
    int valid;
    TQAColorTable *table;
};

static sTexture s_aTexture[TABLE_SIZE];
static int s_nTextures;
static sPalSlot s_aSlot[MAX_SLOTS];
static int s_bPalette = TRUE;
static int s_nFrame;

// The states as lgd3d's callers set them.
static int s_bZWrite = TRUE, s_bZCompare = FALSE;
static int s_bBlend, s_nMultiply = -1;
static float s_fAlpha = 1.0f;
static sTexture *s_pCurrent;
static const ushort *s_pAlphaPal;        // 0x00AA6024
float g_fD6Colour[3] = { 1.0f, 1.0f, 1.0f };
int lgd3d_sync_mode;

// What the context has.
static long s_nAppliedBlend, s_nAppliedSrc, s_nAppliedDst, s_nAppliedOp;
static TQATexture *s_pAppliedTexture;

static void ApplyZ(void)
{
    QASetInt(g_pD6Context, kQATag_ZFunction,
             !g_bD6ZBuffer ? kQAZFunction_None : s_bZCompare ? kQAZFunction_LE : s_bZWrite ? kQAZFunction_True
                                                                                         : kQAZFunction_None);
}

// SetCommonDefaultStates (0x0061DD50): bilinear filtering, perspective
// correct textures, no z compare.
void D6StatesInit(void)
{
    s_bZWrite = TRUE;
    s_bZCompare = FALSE;
    s_bBlend = FALSE;
    s_nMultiply = -1;
    s_fAlpha = 1.0f;
    s_pCurrent = NULL;
    s_nAppliedBlend = s_nAppliedSrc = s_nAppliedDst = s_nAppliedOp = -1;
    s_pAppliedTexture = NULL;
    ApplyZ();
    // Blended triangles in the order they are sent, not sorted by depth.
    QASetInt(g_pD6Context, kQATag_ZSortedHint, 0);
    QASetInt(g_pD6Context, kQATag_PerspectiveZ, kQAPerspectiveZ_Off);
    QASetInt(g_pD6Context, kQATag_TextureFilter, kQATextureFilter_Mid);
    QASetFloat(g_pD6Context, kQATag_ColorBG_a, 1.0f);
    QASetFloat(g_pD6Context, kQATag_ColorBG_r, 0.0f);
    QASetFloat(g_pD6Context, kQATag_ColorBG_g, 0.0f);
    QASetFloat(g_pD6Context, kQATag_ColorBG_b, 0.0f);
}

static void FreeTexture(sTexture *t)
{
    if (t->texture != NULL)
        QATextureDelete(g_pD6Engine, t->texture);
    if (s_pAppliedTexture == t->texture)
        s_pAppliedTexture = NULL;
    if (s_pCurrent == t)
        s_pCurrent = NULL;
    t->texture = NULL;
    t->bm = TOMBSTONE;
    --s_nTextures;
}

static void FreeSlotTextures(int slot)
{
    int i;

    for (i = 0; i < TABLE_SIZE; ++i)
        if (s_aTexture[i].bm > TOMBSTONE && s_aTexture[i].palettized && s_aTexture[i].slot == slot)
            FreeTexture(&s_aTexture[i]);
}

void D6StatesTerm(void)
{
    int i;

    for (i = 0; i < TABLE_SIZE; ++i)
        if (s_aTexture[i].bm > TOMBSTONE)
            FreeTexture(&s_aTexture[i]);
    memset(s_aTexture, 0, sizeof(s_aTexture));
    s_nTextures = 0;
    for (i = 0; i < MAX_SLOTS; ++i) {
        if (s_aSlot[i].table != NULL)
            QAColorTableDelete(g_pD6Engine, s_aSlot[i].table);
        s_aSlot[i].table = NULL;
    }
}

void D6StatesStartFrame(int frame)
{
    s_nFrame = frame;
}

void lgd3d_set_zwrite(int on)
{
    if (s_bZWrite != on) {
        s_bZWrite = on;
        if (g_pD6Context != NULL)
            ApplyZ();
    }
}

void lgd3d_set_zcompare(int on)
{
    if (s_bZCompare != on) {
        s_bZCompare = on;
        if (g_pD6Context != NULL)
            ApplyZ();
    }
}

// cD6States::SetAlphaColor (0x006203D0)
void lgd3d_set_alpha(float alpha)
{
    s_fAlpha = alpha < 0.0f ? 0.0f : alpha > 1.0f ? 1.0f : alpha;
}

// cD6States::EnableAlphaBlending (0x00620430)
void lgd3d_set_blend(int on)
{
    s_bBlend = on;
}

// cD6States::SetAlphaModulateHack (0x006204B0)
void lgd3d_blend_multiply(int mode)
{
    s_nMultiply = mode & 15;
}

// cD6States::ResetDefaultAlphaModulate (0x006205B0)
void lgd3d_blend_normal(void)
{
    s_nMultiply = -1;
}

// cD6States::SetChromaKey (0x00621EC0). The port's transparent texels
// are palette index 0 (BMF_TRANS), whatever its colour.
void lgd3d_set_chromakey(int red, int green, int blue)
{
}

// cD6States::SetAlphaPalette (0x00621EA0)
void lgd3d_set_alpha_pal(const ushort *pal)
{
    s_pAlphaPal = pal;
}

void lgd3d_enable_palette(void)
{
    s_bPalette = TRUE;
}

void lgd3d_disable_palette(void)
{
    s_bPalette = FALSE;
}

void lgd3d_set_colour(int red, int green, int blue)
{
    g_fD6Colour[0] = red * (1.0f / 255.0f);
    g_fD6Colour[1] = green * (1.0f / 255.0f);
    g_fD6Colour[2] = blue * (1.0f / 255.0f);
}

// cD6States::SetPalSlotFlags (0x00621C40)
void lgd3d_set_pal_slot(uint start, uint n, const uchar *pal, int slot)
{
    sPalSlot *s;

    if (slot < 0 || slot >= MAX_SLOTS || start + n > 256)
        return;
    s = &s_aSlot[slot];
    if (s->valid && memcmp(s->pal + start * 3, pal, n * 3) == 0)
        return;
    memcpy(s->pal + start * 3, pal, n * 3);
    s->valid = TRUE;
    if (g_pD6Engine != NULL) {
        // Textures drawn through the old colours are loaded again.
        FreeSlotTextures(slot);
        if (s->table != NULL)
            QAColorTableDelete(g_pD6Engine, s->table);
    }
    s->table = NULL;
}

static TQAColorTable *SlotTable(int slot)
{
    sPalSlot *s = &s_aSlot[slot];
    unsigned long argb[256];
    int i;

    if (s->table != NULL || !s->valid)
        return s->table;
    for (i = 0; i < 256; ++i)
        argb[i] = 0xFF000000UL | (unsigned long)s->pal[i * 3] << 16 | (unsigned long)s->pal[i * 3 + 1] << 8 |
                  s->pal[i * 3 + 2];
    if (QAColorTableNew(g_pD6Engine, kQAColorTable_CL8_RGB32, argb, 0, &s->table) != kQANoErr)
        s->table = NULL;
    return s->table;
}

static sTexture *Find(grs_bitmap *bm, int insert)
{
    unsigned long h = ((unsigned long)bm >> 4) * 2654435761UL;
    int i = (int)(h >> 20) & (TABLE_SIZE - 1), n, free = -1;

    for (n = 0; n < TABLE_SIZE; ++n, i = (i + 1) & (TABLE_SIZE - 1)) {
        if (s_aTexture[i].bm == bm)
            return &s_aTexture[i];
        if (s_aTexture[i].bm == TOMBSTONE) {
            if (free < 0)
                free = i;
        } else if (s_aTexture[i].bm == NULL) {
            if (free < 0)
                free = i;
            break;
        }
    }
    return insert && free >= 0 ? &s_aTexture[free] : NULL;
}

// The texture unused for longest, not this frame's.
static int Evict(void)
{
    int i, oldest = -1;

    for (i = 0; i < TABLE_SIZE; ++i)
        if (s_aTexture[i].bm > TOMBSTONE && s_aTexture[i].frame < s_nFrame &&
            (oldest < 0 || s_aTexture[i].frame < s_aTexture[oldest].frame))
            oldest = i;
    if (oldest < 0)
        return FALSE;
    FreeTexture(&s_aTexture[oldest]);
    return TRUE;
}

// cD6States::load_texture / LoadSurface (0x0061F660, 0x0061FF30)
static int Upload(sTexture *t, grs_bitmap *bm, const ushort *alphaPal)
{
    static ushort s_aSmall[128 * 128];
    TQAImage image;
    TQAImagePixelType type;
    TQAError error;
    ushort *converted = NULL;
    int slot = bm->align < MAX_SLOTS ? bm->align : 0, trans = (bm->flags & BMF_TRANS) != 0, x, y, tries;

    image.width = bm->w;
    image.height = bm->h;
    image.rowBytes = bm->row;
    image.pixmap = bm->bits;
    t->alpha = FALSE;
    t->palettized = FALSE;
    t->slot = (uchar)slot;
    t->alphaPal = alphaPal;
    if (bm->type == BMT_FLAT16) {
        type = kQAPixel_RGB16;
    } else if (bm->type == BMT_FLAT8 && alphaPal != NULL) {
        long count = (long)bm->w * bm->h;

        converted = count <= (long)(sizeof(s_aSmall) / sizeof(s_aSmall[0])) ? s_aSmall
                                                                           : (ushort *)malloc((size_t)count * 2);
        if (converted == NULL)
            return FALSE;
        for (y = 0; y < bm->h; ++y) {
            const uchar *from = bm->bits + y * bm->row;
            ushort *to = converted + y * bm->w;

            for (x = 0; x < bm->w; ++x)
                to[x] = alphaPal[from[x]];
        }
        image.rowBytes = bm->w * 2;
        image.pixmap = converted;
        type = kQAPixel_ARGB16_4444;
        t->alpha = TRUE;
    } else if (bm->type != BMT_FLAT8 || !s_aSlot[slot].valid) {
        return FALSE;
    } else if (s_bPalette && g_bD6CanCL8 && !trans && SlotTable(slot) != NULL) {
        type = kQAPixel_CL8;
        t->palettized = TRUE;
    } else {
        ushort colour[256];
        const uchar *pal = s_aSlot[slot].pal;
        long count = (long)bm->w * bm->h;

        for (x = 0; x < 256; ++x)
            colour[x] = (ushort)((trans ? 0x8000 : 0) | (pal[x * 3] >> 3) << 10 | (pal[x * 3 + 1] >> 3) << 5 |
                                 pal[x * 3 + 2] >> 3);
        if (trans)
            colour[0] = 0;
        converted = count <= (long)(sizeof(s_aSmall) / sizeof(s_aSmall[0])) ? s_aSmall
                                                                           : (ushort *)malloc((size_t)count * 2);
        if (converted == NULL)
            return FALSE;
        for (y = 0; y < bm->h; ++y) {
            const uchar *from = bm->bits + y * bm->row;
            ushort *to = converted + y * bm->w;

            for (x = 0; x < bm->w; ++x)
                to[x] = colour[from[x]];
        }
        image.rowBytes = bm->w * 2;
        image.pixmap = converted;
        type = trans ? kQAPixel_ARGB16 : kQAPixel_RGB16;
        t->alpha = (uchar)trans;
    }
    for (tries = 0;; ++tries) {
        t->texture = NULL;
        error = QATextureNew(g_pD6Engine, kQATexture_NoCompression | kQATexture_FlipOrigin, type, &image, &t->texture);
        if (error == kQANoErr || tries >= 64 || !Evict())
            break;
    }
    if (error == kQANoErr && t->palettized)
        error = QATextureBindColorTable(g_pD6Engine, t->texture, s_aSlot[slot].table);
    if (error == kQANoErr)
        error = QATextureDetach(g_pD6Engine, t->texture);
    if (converted != NULL && converted != s_aSmall)
        free(converted);
    if (error != kQANoErr) {
        if (t->texture != NULL)
            QATextureDelete(g_pD6Engine, t->texture);
        t->texture = NULL;
        ThiefLog("lgd3d: texture %dx%d type %d failed (error %ld)", bm->w, bm->h, (int)type, (long)error);
        return FALSE;
    }
    t->bytes = (long)image.rowBytes * bm->h;
    ++lgd3d_stats.texturesLoaded;
    lgd3d_stats.textureBytes += (int)t->bytes;
    return TRUE;
}

static sTexture *Load(grs_bitmap *bm, const ushort *alphaPal)
{
    sTexture *t = Find(bm, TRUE);

    if (t == NULL)
        return NULL;
    // Loaded for the other kind of drawing (with or without the alpha
    // palette, or with another one): loaded again.
    if (t->bm == bm && t->alphaPal != alphaPal) {
        FreeTexture(t);
        t = Find(bm, TRUE);
        if (t == NULL)
            return NULL;
    }
    if (t->bm != bm) {
        sTexture fresh;

        memset(&fresh, 0, sizeof(fresh));
        // Evicting may free the slot found, never fill it.
        if (!Upload(&fresh, bm, alphaPal))
            return NULL;
        t = Find(bm, TRUE);
        if (t == NULL) {
            QATextureDelete(g_pD6Engine, fresh.texture);
            return NULL;
        }
        *t = fresh;
        t->bm = bm;
        ++s_nTextures;
    }
    t->frame = s_nFrame;
    return t;
}

void lgd3d_load_texture(grs_bitmap *bm)
{
    if (g_pD6Context != NULL && bm != NULL)
        Load(bm, NULL);
}

void lgd3d_unload_texture(grs_bitmap *bm)
{
    sTexture *t = g_pD6Context != NULL && bm != NULL ? Find(bm, FALSE) : NULL;

    if (t != NULL)
        FreeTexture(t);
}

// cD6States::reload_texture (0x0061F910): the bitmap's bits changed.
void lgd3d_reload_texture(grs_bitmap *bm)
{
    lgd3d_unload_texture(bm);
    lgd3d_load_texture(bm);
}

// tmgr's set_texture: NULL (or a bitmap that cannot be loaded) draws
// untextured.
void lgd3d_set_texture(grs_bitmap *bm)
{
    s_pCurrent = g_pD6Context != NULL && bm != NULL
                     ? Load(bm, s_bBlend && bm->type == BMT_FLAT8 ? s_pAlphaPal : NULL) : NULL;
}

float D6StatesApply(int textured, int lit)
{
    long blend, src = -1, dst = -1, op;
    static const long factor[4] = { GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_DST_COLOR };

    if (textured && s_pCurrent == NULL)
        textured = FALSE;
    if (s_bBlend && s_nMultiply >= 0) {
        blend = kQABlend_OpenGL;
        src = factor[s_nMultiply & 3];
        dst = factor[s_nMultiply >> 2 & 3];
    } else if (s_bBlend || (textured && s_pCurrent->alpha)) {
        blend = kQABlend_Interpolate;
    } else {
        blend = kQABlend_PreMultiply;
    }
    if (blend != s_nAppliedBlend || (blend == kQABlend_OpenGL && (src != s_nAppliedSrc || dst != s_nAppliedDst))) {
        // The ATI engine queues triangles and takes a new blend mode at
        // once: without this the triangles still queued are drawn with
        // it (PowerBook, m4.1: objects sent after a cell's lightmaps came
        // out multiplied onto the wall behind them). QAFlush is enough
        // and cheaper than QASync (34 against 38 ms per frame).
        if (lgd3d_sync_mode == 0)
            QAFlush(g_pD6Context);
        else if (lgd3d_sync_mode == 1)
            QASync(g_pD6Context);
    }
    if (blend != s_nAppliedBlend) {
        QASetInt(g_pD6Context, kQATag_Blend, blend);
        s_nAppliedBlend = blend;
    }
    if (blend == kQABlend_OpenGL && (src != s_nAppliedSrc || dst != s_nAppliedDst)) {
        QASetInt(g_pD6Context, kQATagGL_BlendSrc, src);
        QASetInt(g_pD6Context, kQATagGL_BlendDst, dst);
        s_nAppliedSrc = src;
        s_nAppliedDst = dst;
    }
    if (textured) {
        op = lit ? kQATextureOp_Modulate : kQATextureOp_None;
        if (op != s_nAppliedOp) {
            QASetInt(g_pD6Context, kQATag_TextureOp, op);
            s_nAppliedOp = op;
        }
        if (s_pCurrent->texture != s_pAppliedTexture) {
            QASetPtr(g_pD6Context, kQATag_Texture, s_pCurrent->texture);
            s_pAppliedTexture = s_pCurrent->texture;
            ++lgd3d_stats.textureSwitches;
        }
    }
    return s_bBlend && s_nMultiply < 0 ? s_fAlpha : 1.0f;
}

// Port: D6StatesApply's answer to "is there a texture to draw with".
int D6StatesTextured(void)
{
    return s_pCurrent != NULL;
}
