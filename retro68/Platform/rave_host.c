/* Thief PPC host build: one RAVE engine (Platform/rave-host/RAVE.h) for
 * lgd3d, so the hardware renderer runs and can be debugged on Linux. A
 * plain software rasterizer on a memory device that follows what the
 * PowerBook's ATI engine does as far as the port has measured it:
 * samples at the pixel centres (+0.5), texture origin at the bottom left
 * (v = 0 is the image's last row unless kQATexture_FlipOrigin), wrapping
 * textures, perspective correct through invW, a z-buffer
 * (kQATag_ZFunction None, LE, True), the three blend modes with the
 * OpenGL factors lgd3d uses, CL8 textures with a colour table, RGB and
 * ARGB 16-bit textures. Point sampled where the ATI engine filters.
 * Correct, not fast, and no reference: the PowerBook is. */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "thief_rave.h"

struct TQAEngine {
    int unused;
};
struct TQAColorTable {
    unsigned long argb[256];
};
struct TQATexture {
    int width, height;
    TQAImagePixelType type;
    unsigned short *pixels;     /* bottom row first; CL8: one index per entry */
    const TQAColorTable *table;
};
struct TQADrawPrivate {
    TQADeviceMemory buffer;
    float *z;
    const TQATexture *texture;
    unsigned long textureOp, zFunction, blend, blendSrc, blendDst;
    float background[3];
    const TQAVTexture *vertices;
    unsigned long vertexCount;
};

/* ddraw.cpp: the screen's 16-bit format, which the draw buffer has. */
int ThiefDDrawIsRGB555(void);

static TQAEngine gEngine;
static unsigned short *gMemory;
static long gMemoryBytes;

int ThiefRaveDevice(TQADevice *device, int width, int height)
{
    long bytes = (long)width * height * 2;

    if (bytes > gMemoryBytes) {
        free(gMemory);
        gMemory = (unsigned short *)calloc(1, (size_t)bytes);
        gMemoryBytes = gMemory ? bytes : 0;
        if (gMemory == NULL)
            return 0;
    }
    device->deviceType = kQADeviceMemory;
    device->device.memoryDevice.rowBytes = width * 2;
    device->device.memoryDevice.pixelType = ThiefDDrawIsRGB555() ? kQAPixel_RGB16 : kQAPixel_RGB16_565;
    device->device.memoryDevice.width = width;
    device->device.memoryDevice.height = height;
    device->device.memoryDevice.baseAddr = gMemory;
    return 1;
}

void ThiefRaveRect(TQARect *rect, int width, int height)
{
    rect->left = 0;
    rect->top = 0;
    rect->right = width;
    rect->bottom = height;
}

TQAEngine *QADeviceGetFirstEngine(const TQADevice *device)
{
    return device != NULL && device->deviceType == kQADeviceMemory ? &gEngine : NULL;
}

TQAEngine *QADeviceGetNextEngine(const TQADevice *device, const TQAEngine *currentEngine)
{
    return NULL;
}

TQAError QAEngineGestalt(const TQAEngine *engine, TQAGestaltSelector selector, void *response)
{
    static const char name[] = "Thief host software";

    switch (selector) {
    case kQAGestalt_OptionalFeatures:
        *(unsigned long *)response = kQAOptional_Texture | kQAOptional_TextureColor | kQAOptional_AccessDrawBuffer |
                                     kQAOptional_OpenGL | kQAOptional_CL8;
        return kQANoErr;
    case kQAGestalt_FastFeatures:
        *(unsigned long *)response = kQAFast_Texture;
        return kQANoErr;
    case kQAGestalt_VendorID:
        *(long *)response = 0x5446;    /* not Apple: lgd3d skips Apple's software engine */
        return kQANoErr;
    case kQAGestalt_EngineID:
    case kQAGestalt_Revision:
        *(long *)response = 1;
        return kQANoErr;
    case kQAGestalt_ASCIINameLength:
        *(long *)response = (long)strlen(name);
        return kQANoErr;
    case kQAGestalt_ASCIIName:
        strcpy((char *)response, name);
        return kQANoErr;
    case kQAGestalt_TextureMemory:
        *(long *)response = 64L << 20;
        return kQANoErr;
    }
    return kQANotSupported;
}

TQAError QAColorTableNew(const TQAEngine *engine, TQAColorTableType tableType, void *pixelData,
                         long transparentIndexFlag, TQAColorTable **newTable)
{
    TQAColorTable *table = (TQAColorTable *)malloc(sizeof(*table));

    if (table == NULL)
        return kQAOutOfMemory;
    memcpy(table->argb, pixelData, sizeof(table->argb));
    if (transparentIndexFlag)
        table->argb[0] &= 0x00FFFFFFUL;
    *newTable = table;
    return kQANoErr;
}

void QAColorTableDelete(const TQAEngine *engine, TQAColorTable *colorTable)
{
    free(colorTable);
}

TQAError QATextureBindColorTable(const TQAEngine *engine, TQATexture *texture, TQAColorTable *colorTable)
{
    texture->table = colorTable;
    return kQANoErr;
}

TQAError QATextureNew(const TQAEngine *engine, unsigned long flags, TQAImagePixelType pixelType,
                      const TQAImage images[], TQATexture **newTexture)
{
    TQATexture *texture;
    int x, y;

    if (images[0].width & (images[0].width - 1) || images[0].height & (images[0].height - 1))
        return kQAParamErr;
    texture = (TQATexture *)calloc(1, sizeof(*texture));
    if (texture == NULL)
        return kQAOutOfMemory;
    texture->width = (int)images[0].width;
    texture->height = (int)images[0].height;
    texture->type = pixelType;
    texture->pixels = (unsigned short *)malloc((size_t)texture->width * texture->height * 2);
    if (texture->pixels == NULL) {
        free(texture);
        return kQAOutOfMemory;
    }
    /* stored bottom row first: row 0 is v = 0 */
    for (y = 0; y < texture->height; ++y) {
        const unsigned char *from = (const unsigned char *)images[0].pixmap +
                                    ((flags & kQATexture_FlipOrigin) ? y : texture->height - 1 - y) * images[0].rowBytes;
        unsigned short *to = texture->pixels + y * texture->width;

        if (pixelType == kQAPixel_CL8)
            for (x = 0; x < texture->width; ++x)
                to[x] = from[x];
        else
            memcpy(to, from, (size_t)texture->width * 2);
    }
    *newTexture = texture;
    return kQANoErr;
}

/* The image was copied already. */
TQAError QATextureDetach(const TQAEngine *engine, TQATexture *texture)
{
    return kQANoErr;
}

void QATextureDelete(const TQAEngine *engine, TQATexture *texture)
{
    if (texture != NULL)
        free(texture->pixels);
    free(texture);
}

static void SetFloat(TQADrawContext *dc, TQATagFloat tag, float value)
{
    if (tag >= kQATag_ColorBG_r && tag <= kQATag_ColorBG_b)
        dc->drawPrivate->background[tag - kQATag_ColorBG_r] = value;
}

static void SetInt(TQADrawContext *dc, TQATagInt tag, unsigned long value)
{
    TQADrawPrivate *p = dc->drawPrivate;

    if (tag == kQATag_TextureOp)
        p->textureOp = value;
    else if (tag == kQATag_ZFunction)
        p->zFunction = value;
    else if (tag == kQATag_Blend)
        p->blend = value;
    else if (tag == kQATagGL_BlendSrc)
        p->blendSrc = value;
    else if (tag == kQATagGL_BlendDst)
        p->blendDst = value;
}

static void SetPtr(TQADrawContext *dc, TQATagPtr tag, const void *value)
{
    if (tag == kQATag_Texture)
        dc->drawPrivate->texture = (const TQATexture *)value;
}

/* A screen pixel as r, g, b in 0..1. */
static void Unpack(unsigned int pixel, TQAImagePixelType type, float *rgb)
{
    if (type == kQAPixel_RGB16_565) {
        rgb[0] = (pixel >> 11 & 31) / 31.0f;
        rgb[1] = (pixel >> 5 & 63) / 63.0f;
    } else {
        rgb[0] = (pixel >> 10 & 31) / 31.0f;
        rgb[1] = (pixel >> 5 & 31) / 31.0f;
    }
    rgb[2] = (pixel & 31) / 31.0f;
}

static unsigned short Pack(const float *rgb, TQAImagePixelType type)
{
    int c[3], k;

    for (k = 0; k < 3; ++k) {
        float v = rgb[k] < 0.0f ? 0.0f : rgb[k] > 1.0f ? 1.0f : rgb[k];

        c[k] = (int)(v * (k == 1 && type == kQAPixel_RGB16_565 ? 63.0f : 31.0f) + 0.5f);
    }
    if (type == kQAPixel_RGB16_565)
        return (unsigned short)(c[0] << 11 | c[1] << 5 | c[2]);
    return (unsigned short)(c[0] << 10 | c[1] << 5 | c[2]);
}

/* A texel as r, g, b, a. */
static void Texel(const TQATexture *t, float u, float v, float *rgba)
{
    unsigned int pixel = t->pixels[((int)floorf(v * t->height) & (t->height - 1)) * t->width +
                                   ((int)floorf(u * t->width) & (t->width - 1))];

    rgba[3] = 1.0f;
    if (t->type == kQAPixel_CL8) {
        unsigned long argb = t->table ? t->table->argb[pixel & 255] : 0xFFFF00FFUL;

        rgba[0] = (argb >> 16 & 255) / 255.0f;
        rgba[1] = (argb >> 8 & 255) / 255.0f;
        rgba[2] = (argb & 255) / 255.0f;
        rgba[3] = (argb >> 24 & 255) / 255.0f;
    } else if (t->type == kQAPixel_ARGB16_4444) {
        rgba[0] = (pixel >> 8 & 15) / 15.0f;
        rgba[1] = (pixel >> 4 & 15) / 15.0f;
        rgba[2] = (pixel & 15) / 15.0f;
        rgba[3] = (pixel >> 12 & 15) / 15.0f;
    } else {
        Unpack(pixel, t->type, rgba);
        if (t->type == kQAPixel_ARGB16)
            rgba[3] = pixel & 0x8000 ? 1.0f : 0.0f;
    }
}

static float Factor(unsigned long f, const float *src, const float *dst, int k)
{
    switch (f) {
    case 0: return 0.0f;
    case 1: return 1.0f;
    case 0x0300: return src[k];
    case 0x0302: return src[3];
    case 0x0303: return 1.0f - src[3];
    case 0x0306: return dst[k];
    }
    return 1.0f;
}

enum { kInvW, kU, kV, kR, kG, kB, kA, kZ, kCount };

/* One triangle; texture NULL draws the vertices' colours. Edge functions
   at the pixel centres with a top-left fill rule. */
static void Triangle(const TQADrawContext *dc, float (*a)[kCount], const float *x, const float *y,
                     const TQATexture *texture)
{
    const TQADrawPrivate *p = dc->drawPrivate;
    float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    int i0 = 0, i1 = 1, i2 = 2, px, py, k, left, right, top, bottom;

    if (area == 0.0f)
        return;
    if (area < 0.0f) {
        i1 = 2;
        i2 = 1;
        area = -area;
    }
    left = (int)floorf(fminf(x[0], fminf(x[1], x[2])));
    right = (int)ceilf(fmaxf(x[0], fmaxf(x[1], x[2])));
    top = (int)floorf(fminf(y[0], fminf(y[1], y[2])));
    bottom = (int)ceilf(fmaxf(y[0], fmaxf(y[1], y[2])));
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    if (right > p->buffer.width) right = (int)p->buffer.width;
    if (bottom > p->buffer.height) bottom = (int)p->buffer.height;
    for (py = top; py < bottom; ++py) {
        unsigned short *line = (unsigned short *)((char *)p->buffer.baseAddr + py * p->buffer.rowBytes);
        float *zline = p->z ? p->z + py * p->buffer.width : NULL;
        float fy = (float)py + 0.5f;

        for (px = left; px < right; ++px) {
            float fx = (float)px + 0.5f;
            float w0 = (x[i2] - x[i1]) * (fy - y[i1]) - (y[i2] - y[i1]) * (fx - x[i1]);
            float w1 = (x[i0] - x[i2]) * (fy - y[i2]) - (y[i0] - y[i2]) * (fx - x[i2]);
            float w2 = (x[i1] - x[i0]) * (fy - y[i0]) - (y[i1] - y[i0]) * (fx - x[i0]);
            float value[kCount], src[4], dst[3], out[3];

            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f)
                continue;
            if ((w0 == 0.0f && !(y[i2] < y[i1] || (y[i2] == y[i1] && x[i2] > x[i1]))) ||
                (w1 == 0.0f && !(y[i0] < y[i2] || (y[i0] == y[i2] && x[i0] > x[i2]))) ||
                (w2 == 0.0f && !(y[i1] < y[i0] || (y[i1] == y[i0] && x[i1] > x[i0]))))
                continue;
            for (k = 0; k < kCount; ++k)
                value[k] = (a[i0][k] * w0 + a[i1][k] * w1 + a[i2][k] * w2) / area;
            if (zline != NULL && p->zFunction == kQAZFunction_LE && value[kZ] > zline[px])
                continue;
            if (texture != NULL) {
                float w = value[kInvW] != 0.0f ? 1.0f / value[kInvW] : 0.0f;

                Texel(texture, value[kU] * w, value[kV] * w, src);
                if (p->textureOp & kQATextureOp_Modulate)
                    for (k = 0; k < 3; ++k)
                        src[k] *= value[kR + k];
                src[3] *= value[kA];
            } else {
                for (k = 0; k < 4; ++k)
                    src[k] = value[kR + k];
            }
            Unpack(line[px], p->buffer.pixelType, dst);
            for (k = 0; k < 3; ++k) {
                if (p->blend == kQABlend_OpenGL)
                    out[k] = src[k] * Factor(p->blendSrc, src, dst, k) + dst[k] * Factor(p->blendDst, src, dst, k);
                else if (p->blend == kQABlend_Interpolate)
                    out[k] = src[k] * src[3] + dst[k] * (1.0f - src[3]);
                else
                    out[k] = src[k] + dst[k] * (1.0f - src[3]);
            }
            line[px] = Pack(out, p->buffer.pixelType);
            if (zline != NULL && p->zFunction != kQAZFunction_None)
                zline[px] = value[kZ];
        }
    }
}

static void DrawTriTexture(const TQADrawContext *dc, const TQAVTexture *v0, const TQAVTexture *v1,
                           const TQAVTexture *v2, unsigned long flags)
{
    const TQAVTexture *v[3] = { v0, v1, v2 };
    float a[3][kCount], x[3], y[3];
    int i;

    if (dc->drawPrivate->texture == NULL)
        return;
    for (i = 0; i < 3; ++i) {
        x[i] = v[i]->x;
        y[i] = v[i]->y;
        a[i][kInvW] = v[i]->invW;
        a[i][kU] = v[i]->uOverW;
        a[i][kV] = v[i]->vOverW;
        a[i][kR] = v[i]->kd_r;
        a[i][kG] = v[i]->kd_g;
        a[i][kB] = v[i]->kd_b;
        a[i][kA] = v[i]->a;
        a[i][kZ] = v[i]->z;
    }
    Triangle(dc, a, x, y, dc->drawPrivate->texture);
}

static void DrawTriGouraud(const TQADrawContext *dc, const TQAVGouraud *v0, const TQAVGouraud *v1,
                           const TQAVGouraud *v2, unsigned long flags)
{
    const TQAVGouraud *v[3] = { v0, v1, v2 };
    float a[3][kCount], x[3], y[3];
    int i;

    for (i = 0; i < 3; ++i) {
        x[i] = v[i]->x;
        y[i] = v[i]->y;
        a[i][kInvW] = v[i]->invW;
        a[i][kU] = a[i][kV] = 0.0f;
        a[i][kR] = v[i]->r;
        a[i][kG] = v[i]->g;
        a[i][kB] = v[i]->b;
        a[i][kA] = v[i]->a;
        a[i][kZ] = v[i]->z;
    }
    Triangle(dc, a, x, y, NULL);
}

static void RenderStart(const TQADrawContext *dc, const TQARect *dirtyRect, const TQADrawContext *initial)
{
    const TQADrawPrivate *p = dc->drawPrivate;
    int y, x;
    unsigned short colour = Pack(p->background, p->buffer.pixelType);

    for (y = 0; y < p->buffer.height; ++y) {
        unsigned short *line = (unsigned short *)((char *)p->buffer.baseAddr + y * p->buffer.rowBytes);
        for (x = 0; x < p->buffer.width; ++x)
            line[x] = colour;
    }
    if (p->z != NULL)
        for (x = 0; x < p->buffer.width * p->buffer.height; ++x)
            p->z[x] = 1.0f;
}

static TQAError RenderEnd(const TQADrawContext *dc, const TQARect *modifiedRect)
{
    return kQANoErr;
}

static TQAError Sync(const TQADrawContext *dc)
{
    return kQANoErr;
}

static void SubmitVerticesTexture(const TQADrawContext *dc, unsigned long count, const TQAVTexture *vertices)
{
    dc->drawPrivate->vertices = vertices;
    dc->drawPrivate->vertexCount = count;
}

static void DrawTriMeshTexture(const TQADrawContext *dc, unsigned long count, const TQAIndexedTriangle *triangles)
{
    const TQADrawPrivate *p = dc->drawPrivate;
    unsigned long i;

    for (i = 0; i < count; ++i) {
        const unsigned long *v = triangles[i].vertices;

        if (v[0] < p->vertexCount && v[1] < p->vertexCount && v[2] < p->vertexCount)
            DrawTriTexture(dc, &p->vertices[v[0]], &p->vertices[v[1]], &p->vertices[v[2]],
                           triangles[i].triangleFlags);
    }
}

static TQAError AccessDrawBuffer(const TQADrawContext *dc, TQAPixelBuffer *buffer)
{
    *buffer = dc->drawPrivate->buffer;
    return kQANoErr;
}

static TQAError AccessDrawBufferEnd(const TQADrawContext *dc, const TQARect *dirtyRect)
{
    return kQANoErr;
}

TQAError QADrawContextNew(const TQADevice *device, const TQARect *rect, const TQAClip *clip,
                          const TQAEngine *engine, unsigned long flags, TQADrawContext **newDrawContext)
{
    TQADrawContext *dc;
    TQADrawPrivate *p;

    if (device == NULL || device->deviceType != kQADeviceMemory || engine != &gEngine)
        return kQAParamErr;
    dc = (TQADrawContext *)calloc(1, sizeof(*dc));
    p = (TQADrawPrivate *)calloc(1, sizeof(*p));
    if (dc == NULL || p == NULL) {
        free(dc);
        free(p);
        return kQAOutOfMemory;
    }
    p->buffer = device->device.memoryDevice;
    p->buffer.baseAddr = (char *)p->buffer.baseAddr + rect->top * p->buffer.rowBytes + rect->left * 2;
    p->buffer.width = rect->right - rect->left;
    p->buffer.height = rect->bottom - rect->top;
    if (!(flags & kQAContext_NoZBuffer))
        p->z = (float *)malloc(sizeof(float) * (size_t)(p->buffer.width * p->buffer.height));
    dc->drawPrivate = p;
    dc->version = kQAVersion_1_6;
    dc->setFloat = SetFloat;
    dc->setInt = SetInt;
    dc->setPtr = SetPtr;
    dc->drawTriTexture = DrawTriTexture;
    dc->drawTriGouraud = DrawTriGouraud;
    dc->renderStart = RenderStart;
    dc->renderEnd = RenderEnd;
    dc->sync = Sync;
    dc->flush = Sync;
    dc->submitVerticesTexture = SubmitVerticesTexture;
    dc->drawTriMeshTexture = DrawTriMeshTexture;
    dc->accessDrawBuffer = AccessDrawBuffer;
    dc->accessDrawBufferEnd = AccessDrawBufferEnd;
    *newDrawContext = dc;
    return kQANoErr;
}

void QADrawContextDelete(TQADrawContext *drawContext)
{
    if (drawContext != NULL) {
        free(drawContext->drawPrivate->z);
        free(drawContext->drawPrivate);
    }
    free(drawContext);
}
