/* Thief PPC Phase 0: RAVE probe (docs/plan.md "3D API", milestone m0.3).
 *
 * Checks on the real Mac what the original's Direct3D 6 renderer (lgd3d)
 * needs from the RAVE engine and writes ThiefRave.log next to the
 * application:
 *   - every engine with vendor/engine id, optional and fast feature masks,
 *     texture memory;
 *   - texture formats lgd3d uses: 8-bit palettized (CL8, Thief's textures),
 *     RGB 555, ARGB 1555 and ARGB 4444;
 *   - the lightmap path without multi-texturing: base texture, then the
 *     lightmap multiplied onto the frame with OpenGL blending (DST_COLOR,
 *     ZERO), as lgd3d's second pass does;
 *   - depth fog (linear) and alpha blending.
 * The four test scenes are drawn into one 640x480 double-buffered draw
 * context and read back (QAAccessDrawBuffer) into ThiefRave.ppm, the
 * screenshot of the milestone. No game data is used: the textures are
 * generated here.
 */

#include <Quickdraw.h>
#include <Windows.h>
#include <Events.h>
#include <Fonts.h>
#include <Menus.h>
#include <RAVE.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Unresolved weak imports have a NULL address (CMakeLists.txt). */
extern __typeof(QADeviceGetFirstEngine) QADeviceGetFirstEngine __attribute__((weak));

#define W 640
#define H 480
#define TEX 64

/* OpenGL blend factors for kQATagGL_BlendSrc/Dst (kQABlend_OpenGL). */
#define GL_ZERO 0
#define GL_ONE 1
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_DST_COLOR 0x0306

static FILE *logfile;

static void say(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(logfile, fmt, ap);
    va_end(ap);
    fflush(logfile);
}

static const char *bits(unsigned long mask, const char *const names[], int n, char *out)
{
    int i;
    out[0] = 0;
    for (i = 0; i < n; i++)
        if ((mask >> i) & 1 && names[i]) {
            strcat(out, names[i]);
            strcat(out, " ");
        }
    return out;
}

static const char *const optional_names[31] = {
    "DeepZ", "Texture", "TextureHQ", "TextureColor", "Blend", "BlendAlpha", "Antialias",
    "ZSorted", "PerspectiveZ", "OpenGL", "NoClear", "CSG", "BoundToDevice", "CL4", "CL8",
    "BufferComposite", "NoDither", "FogAlpha", "FogDepth", "MultiTextures", "MipmapBias",
    "ChannelMask", "ZBufferMask", "AlphaTest", "AccessTexture", "AccessBitmap",
    "AccessDrawBuffer", "AccessZBuffer", "ClearDrawBuffer", "ClearZBuffer",
    "OffscreenDrawContexts"};
static const char *const optional2_names[13] = {
    NULL, "TextureDrawContexts", "BitmapDrawContexts", "Busy", "SwapBuffers", "Chromakey",
    "NonRelocatable", "NoCopy", "PriorityBits", "FlipOrigin", "BitmapScale",
    "DrawContextScale", "DrawContextNonRelocatable"};
static const char *const fast_names[14] = {
    "Line", "Gouraud", "Texture", "TextureHQ", "Blend", "Antialiasing", "ZSorted", "CL4",
    "CL8", "FogAlpha", "FogDepth", "MultiTextures", "BitmapScale", "DrawContextScale"};

static TQAEngine *pick_engine(TQADevice *device)
{
    TQAEngine *e, *best = NULL;
    char text[512];
    for (e = QADeviceGetFirstEngine(device); e; e = QADeviceGetNextEngine(device, e)) {
        long vendor = 0, id = 0, len = 0, mem = 0;
        unsigned long opt = 0, opt2 = 0, fast = 0;
        char name[256] = "?";
        QAEngineGestalt(e, kQAGestalt_VendorID, &vendor);
        QAEngineGestalt(e, kQAGestalt_EngineID, &id);
        QAEngineGestalt(e, kQAGestalt_OptionalFeatures, &opt);
        QAEngineGestalt(e, kQAGestalt_OptionalFeatures2, &opt2);
        QAEngineGestalt(e, kQAGestalt_FastFeatures, &fast);
        QAEngineGestalt(e, kQAGestalt_TextureMemory, &mem);
        if (QAEngineGestalt(e, kQAGestalt_ASCIINameLength, &len) == kQANoErr && len > 0 &&
            len < (long)sizeof name)
            QAEngineGestalt(e, kQAGestalt_ASCIIName, name);
        say("engine \"%s\" vendor %ld id %ld texture memory %ld\n", name, vendor, id, mem);
        say("  optional 0x%08lX: %s\n", opt, bits(opt, optional_names, 31, text));
        say("  optional2 0x%08lX: %s\n", opt2, bits(opt2, optional2_names, 13, text));
        say("  fast 0x%08lX: %s\n", fast, bits(fast, fast_names, 14, text));
        /* The hardware engine: the first one not from Apple (vendor 0 is
           Apple's software engine), else whatever is there. */
        if (!best || (vendor != 0 && id != 0))
            best = e;
    }
    return best;
}

/* Generated textures: a brick-like pattern for the base, a soft light spot
   for the lightmap, a translucent "water" for alpha blending. */
static unsigned char cl8[TEX * TEX];
static unsigned long cl8_pal[256];
static unsigned short rgb555[TEX * TEX], light555[TEX * TEX], argb4444[TEX * TEX],
    argb1555[TEX * TEX];

static void make_textures(void)
{
    int x, y, i;
    for (i = 0; i < 256; i++) {
        int r = 60 + i * 150 / 255, g = 45 + i * 110 / 255, b = 35 + i * 80 / 255;
        cl8_pal[i] = ((unsigned long)r << 16) | ((unsigned long)g << 8) | (unsigned long)b;
    }
    for (y = 0; y < TEX; y++)
        for (x = 0; x < TEX; x++) {
            int row = y / 16, off = (row & 1) * 16;
            int mortar = (y % 16) < 2 || ((x + off) % 32) < 2;
            int shade = mortar ? 20 : 120 + ((x * 7 + y * 13) % 60) + ((x + off) / 32) * 20;
            int r, g, b;
            cl8[y * TEX + x] = (unsigned char)shade;
            r = (int)((cl8_pal[shade] >> 16) & 255) >> 3;
            g = (int)((cl8_pal[shade] >> 8) & 255) >> 3;
            b = (int)(cl8_pal[shade] & 255) >> 3;
            rgb555[y * TEX + x] = (unsigned short)((r << 10) | (g << 5) | b);
            argb1555[y * TEX + x] = (unsigned short)(((x / 8 + y / 8) & 1 ? 0x8000 : 0) |
                                                     (r << 10) | (g << 5) | b);
            {
                float dx = (x - 32) / 32.0f, dy = (y - 32) / 32.0f;
                float l = 1.0f - (dx * dx + dy * dy);
                int v;
                if (l < 0.15f)
                    l = 0.15f;
                v = (int)(l * 31.0f);
                light555[y * TEX + x] = (unsigned short)((v << 10) | (v << 5) | (v * 3 / 4));
            }
            {
                int a = 6 + ((x + y) / 4 % 6), wv = 8 + (int)(4 * sinf(x * 0.4f) + 4 * sinf(y * 0.3f));
                argb4444[y * TEX + x] = (unsigned short)((a << 12) | (2 << 8) | (wv << 4) | 12);
            }
        }
}

static TQATexture *new_texture(TQAEngine *e, TQAImagePixelType type, void *pixels,
                               long rowbytes, const char *what)
{
    TQAImage img;
    TQATexture *t = NULL;
    TQAError err;
    img.width = TEX;
    img.height = TEX;
    img.rowBytes = rowbytes;
    img.pixmap = pixels;
    err = QATextureNew(e, kQATexture_NoCompression | kQATexture_FlipOrigin, type, &img, &t);
    if (err == kQANoErr && type == kQAPixel_CL8) {
        TQAColorTable *ct = NULL;
        err = QAColorTableNew(e, kQAColorTable_CL8_RGB32, cl8_pal, 0, &ct);
        if (err == kQANoErr)
            err = QATextureBindColorTable(e, t, ct);
    }
    if (err == kQANoErr)
        err = QATextureDetach(e, t);
    say("texture %-10s: %s (error %ld)\n", what, err == kQANoErr ? "ok" : "FAILED", (long)err);
    return err == kQANoErr ? t : NULL;
}

/* A perspective quad (floor or wall) in a 320x240 cell, as screen-space
   vertices with 1/w, the way lgd3d hands D3DTLVERTEX fans to Direct3D. */
static void quad(TQADrawContext *dc, float cx, float cy, float zscale, float shade,
                 float alpha)
{
    TQAVTexture v[4];
    static const float px[4] = {-1, 1, 1, -1}, pz[4] = {1, 1, 4, 4};
    int i;
    memset(v, 0, sizeof v);
    for (i = 0; i < 4; i++) {
        float w = pz[i] * zscale;
        float sx = cx + px[i] * 140.0f / w;
        float sy = cy - 40.0f + 120.0f / w;
        float u = (px[i] + 1) * 2.0f, vv = pz[i] * 1.5f;
        v[i].x = sx;
        v[i].y = sy;
        v[i].z = 1.0f - 1.0f / (w + 1.0f);
        v[i].invW = 1.0f / w;
        v[i].uOverW = u / w;
        v[i].vOverW = vv / w;
        v[i].r = v[i].g = v[i].b = 1.0f;
        v[i].a = alpha;
        v[i].kd_r = v[i].kd_g = v[i].kd_b = shade;
    }
    QADrawTriTexture(dc, &v[0], &v[1], &v[2], kQATriFlags_None);
    QADrawTriTexture(dc, &v[0], &v[2], &v[3], kQATriFlags_None);
}

static void save_ppm(TQADrawContext *dc)
{
    TQAPixelBuffer pm;
    FILE *f;
    int x, y;
    if (QAAccessDrawBuffer(dc, &pm) != kQANoErr) {
        say("draw buffer access FAILED\n");
        return;
    }
    say("draw buffer %ldx%ld rowbytes %ld pixel type %d\n", pm.width, pm.height,
        pm.rowBytes, (int)pm.pixelType);
    f = fopen("ThiefRave.ppm", "wb");
    if (f) {
        fprintf(f, "P6\n%ld %ld\n255\n", pm.width, pm.height);
        for (y = 0; y < pm.height; y++) {
            const unsigned char *row = (const unsigned char *)pm.baseAddr + y * pm.rowBytes;
            for (x = 0; x < pm.width; x++) {
                unsigned char rgb[3];
                if (pm.pixelType == kQAPixel_RGB32 || pm.pixelType == kQAPixel_ARGB32) {
                    rgb[0] = row[x * 4 + 1];
                    rgb[1] = row[x * 4 + 2];
                    rgb[2] = row[x * 4 + 3];
                } else {
                    unsigned p = ((unsigned)row[x * 2] << 8) | row[x * 2 + 1];
                    rgb[0] = (unsigned char)(((p >> 10) & 31) * 255 / 31);
                    rgb[1] = (unsigned char)(((p >> 5) & 31) * 255 / 31);
                    rgb[2] = (unsigned char)((p & 31) * 255 / 31);
                }
                fwrite(rgb, 1, 3, f);
            }
        }
        fclose(f);
    }
    QAAccessDrawBufferEnd(dc, NULL);
}

int main(void)
{
    TQADevice device;
    TQARect rect;
    TQAEngine *engine;
    TQADrawContext *dc = NULL;
    TQATexture *t_cl8, *t_555, *t_light, *t_4444, *t_1555;
    WindowPtr win;
    Rect wr, sb;
    TQAError err;
    unsigned long start;

    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    InitCursor();
    logfile = fopen("ThiefRave.log", "w");
    if (!logfile)
        return 1;
    say("Thief PPC RAVE probe (m0.3)\n");
    if (QADeviceGetFirstEngine == NULL) {
        say("QuickDraw 3D RAVE not installed\n");
        fclose(logfile);
        return 0;
    }

    sb = qd.screenBits.bounds;
    SetRect(&wr, (sb.right - W) / 2, (sb.bottom - H) / 2, (sb.right - W) / 2 + W,
            (sb.bottom - H) / 2 + H);
    win = NewCWindow(NULL, &wr, (ConstStr255Param)"\pThief RAVE probe", true, plainDBox, (WindowPtr)-1, false, 0);
    SetPort(win);
    PaintRect(&win->portRect);

    device.deviceType = kQADeviceGDevice;
    device.device.gDevice = GetMainDevice();
    engine = pick_engine(&device);
    if (!engine) {
        say("no RAVE engine for the main device\n");
        goto done;
    }
    rect.left = wr.left;
    rect.top = wr.top;
    rect.right = wr.right;
    rect.bottom = wr.bottom;
    err = QADrawContextNew(&device, &rect, NULL, engine, kQAContext_DoubleBuffer, &dc);
    say("draw context %dx%d double buffered: %s (error %ld)\n", W, H,
        err == kQANoErr ? "ok" : "FAILED", (long)err);
    if (err != kQANoErr)
        goto done;

    make_textures();
    t_cl8 = new_texture(engine, kQAPixel_CL8, cl8, TEX, "CL8");
    t_555 = new_texture(engine, kQAPixel_RGB16, rgb555, TEX * 2, "RGB555");
    t_light = new_texture(engine, kQAPixel_RGB16, light555, TEX * 2, "lightmap");
    t_4444 = new_texture(engine, kQAPixel_ARGB16_4444, argb4444, TEX * 2, "ARGB4444");
    t_1555 = new_texture(engine, kQAPixel_ARGB16, argb1555, TEX * 2, "ARGB1555");

    QASetInt(dc, kQATag_ZFunction, kQAZFunction_LE);
    QASetInt(dc, kQATag_TextureFilter, kQATextureFilter_Mid);
    QASetInt(dc, kQATag_TextureOp, kQATextureOp_Modulate);
    QASetInt(dc, kQATag_DontSwap, 1);
    QASetFloat(dc, kQATag_ColorBG_a, 1.0f);
    QASetFloat(dc, kQATag_ColorBG_r, 0.05f);
    QASetFloat(dc, kQATag_ColorBG_g, 0.05f);
    QASetFloat(dc, kQATag_ColorBG_b, 0.08f);

    start = TickCount();
    QARenderStart(dc, NULL, NULL);

    /* 1 (top left): CL8 texture, the format of Thief's world textures. */
    if (t_cl8) {
        QASetPtr(dc, kQATag_Texture, t_cl8);
        quad(dc, 160, 120, 1.0f, 1.0f, 1.0f);
    }
    /* 2 (top right): RGB555 base, then the lightmap multiplied onto it
       (lgd3d's two-pass lightmaps without multi-texturing). */
    if (t_555) {
        QASetPtr(dc, kQATag_Texture, t_555);
        quad(dc, 480, 120, 1.0f, 1.0f, 1.0f);
        if (t_light) {
            QASetInt(dc, kQATag_Blend, kQABlend_OpenGL);
            QASetInt(dc, kQATagGL_BlendSrc, GL_DST_COLOR);
            QASetInt(dc, kQATagGL_BlendDst, GL_ZERO);
            QASetInt(dc, kQATag_ZFunction, kQAZFunction_LE);
            QASetPtr(dc, kQATag_Texture, t_light);
            quad(dc, 480, 120, 1.0f, 1.0f, 1.0f);
            QASetInt(dc, kQATag_Blend, kQABlend_PreMultiply);
        }
    }
    /* 3 (bottom left): linear depth fog; start and end are in w (eye
       distance), not in z (first run with 0.5/0.9 fogged everything). */
    if (t_555) {
        QASetInt(dc, kQATag_FogMode, kQAFogMode_Linear);
        QASetFloat(dc, kQATag_FogColor_a, 1.0f);
        QASetFloat(dc, kQATag_FogColor_r, 0.10f);
        QASetFloat(dc, kQATag_FogColor_g, 0.12f);
        QASetFloat(dc, kQATag_FogColor_b, 0.18f);
        QASetFloat(dc, kQATag_FogStart, 1.5f);
        QASetFloat(dc, kQATag_FogEnd, 4.0f);
        QASetPtr(dc, kQATag_Texture, t_555);
        quad(dc, 160, 360, 1.0f, 1.0f, 1.0f);
        QASetInt(dc, kQATag_FogMode, kQAFogMode_None);
    }
    /* 4 (bottom right): ARGB1555 cut-out under ARGB4444 translucency
       (water, windows). */
    if (t_1555) {
        QASetPtr(dc, kQATag_Texture, t_1555);
        quad(dc, 480, 360, 1.0f, 1.0f, 1.0f);
    }
    if (t_4444) {
        QASetInt(dc, kQATag_Blend, kQABlend_OpenGL);
        QASetInt(dc, kQATagGL_BlendSrc, GL_SRC_ALPHA);
        QASetInt(dc, kQATagGL_BlendDst, GL_ONE_MINUS_SRC_ALPHA);
        QASetPtr(dc, kQATag_Texture, t_4444);
        quad(dc, 480, 360, 0.8f, 1.0f, 1.0f);
        QASetInt(dc, kQATag_Blend, kQABlend_PreMultiply);
    }
    QASync(dc);
    say("drawing took %lu ticks\n", TickCount() - start);
    save_ppm(dc);
    QASetInt(dc, kQATag_DontSwap, 0);
    err = QARenderEnd(dc, NULL);
    say("render end: error %ld\n", (long)err);
    start = TickCount();
    while (TickCount() - start < 300)
        ;
    QADrawContextDelete(dc);

done:
    say("done\n");
    fclose(logfile);
    return 0;
}
