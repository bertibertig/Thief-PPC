// Thief PPC: lgd3d's device (x:\prj\tech\libsrc\lgd3d\d6Frame.cpp,
// d6Render.cpp).
//
// cD6Frame (0x00625680) takes the display's DirectDraw, creates the
// Direct3D 6 device on the back buffer and a z-buffer when asked
// (CreateDepthBuffer 0x006262E0) and reads the device's capabilities
// (ExamineRenderingCapabilities 0x00626070); cD6Renderer::StartFrame
// (0x00626510) is BeginScene and the start of the texture manager's
// frame, EndFrame EndScene. The port's device is a RAVE draw context on
// the screen rectangle that shows the game (Platform/thief_rave.h),
// double buffered: QARenderStart clears it, QARenderEnd shows it. The
// engine must map textures in hardware and blend with OpenGL factors
// (the lightmap pass); Apple's software engine does not count, it is
// slower than the software renderer.

#include "d6_.h"

#include <string.h>

#include "thief_platform.h"
#include "thief_rave.h"

TQAEngine *g_pD6Engine;
TQADrawContext *g_pD6Context;
int g_nD6Width, g_nD6Height;
int g_bD6ZBuffer, g_bD6CanCL8;
lgd3ds_stats lgd3d_stats;

static TQAEngine *ChooseEngine(TQADevice *device, int spew)
{
    const unsigned long need = kQAOptional_Texture | kQAOptional_TextureColor | kQAOptional_OpenGL;
    TQAEngine *engine, *chosen = NULL;

    for (engine = QADeviceGetFirstEngine(device); engine != NULL; engine = QADeviceGetNextEngine(device, engine)) {
        long vendor = -1, id = -1, length = 0, memory = 0;
        unsigned long optional = 0, fast = 0;
        char name[256] = "";

        QAEngineGestalt(engine, kQAGestalt_VendorID, &vendor);
        QAEngineGestalt(engine, kQAGestalt_EngineID, &id);
        QAEngineGestalt(engine, kQAGestalt_OptionalFeatures, &optional);
        QAEngineGestalt(engine, kQAGestalt_FastFeatures, &fast);
        QAEngineGestalt(engine, kQAGestalt_TextureMemory, &memory);
        if (QAEngineGestalt(engine, kQAGestalt_ASCIINameLength, &length) == kQANoErr && length > 0 &&
            length < (long)sizeof(name))
            QAEngineGestalt(engine, kQAGestalt_ASCIIName, name);
        if (spew)
            ThiefLogAlways("lgd3d: RAVE engine \"%s\" vendor %ld id %ld optional 0x%08lX fast 0x%08lX texture memory %ld",
                           name, vendor, id, optional, fast, memory);
        if (chosen == NULL && !(vendor == kQAVendor_Apple && id == kQAEngine_AppleSW) && (optional & need) == need &&
            (fast & kQAFast_Texture)) {
            chosen = engine;
            g_bD6CanCL8 = (optional & kQAOptional_CL8) != 0;
        }
    }
    return chosen;
}

int D6FrameCreate(lgd3ds_device_info *info)
{
    TQADevice device;
    TQARect rect;
    TQAError error;
    unsigned long flags = kQAContext_DoubleBuffer;

    if (!ThiefRaveDevice(&device, info->width, info->height)) {
        ThiefLogAlways("lgd3d: no RAVE (QuickDraw 3D)");
        return FALSE;
    }
    g_pD6Engine = ChooseEngine(&device, TRUE);
    if (g_pD6Engine == NULL) {
        ThiefLogAlways("lgd3d: no RAVE engine with hardware texture mapping");
        return FALSE;
    }
    // Port: the screen in the game's mode, as Direct3D's full screen
    // device (the context then covers it).
    ThiefShellHardwareDisplay(TRUE);
    ThiefRaveRect(&rect, info->width, info->height);
    if (!(info->flags & LGD3DF_ZBUFFER))
        flags |= kQAContext_NoZBuffer;
    error = QADrawContextNew(&device, &rect, NULL, g_pD6Engine, flags, &g_pD6Context);
    if (error != kQANoErr && (info->flags & LGD3DF_ZBUFFER)) {
        // CreateDepthBuffer failing drops the flag and goes on without.
        ThiefLogAlways("lgd3d: no z-buffer (error %ld)", (long)error);
        info->flags &= ~LGD3DF_ZBUFFER;
        error = QADrawContextNew(&device, &rect, NULL, g_pD6Engine, flags | kQAContext_NoZBuffer, &g_pD6Context);
    }
    if (error != kQANoErr || g_pD6Context == NULL) {
        ThiefLogAlways("lgd3d: RAVE draw context %dx%d failed (error %ld)", info->width, info->height, (long)error);
        g_pD6Context = NULL;
        g_pD6Engine = NULL;
        ThiefShellHardwareDisplay(FALSE);
        return FALSE;
    }
    g_nD6Width = info->width;
    g_nD6Height = info->height;
    g_bD6ZBuffer = (info->flags & LGD3DF_ZBUFFER) != 0;
    // No multi-texturing through RAVE: the two-pass lightmaps.
    info->flags &= ~LGD3DF_MULTI_TEXTURING;
    ThiefLogAlways("lgd3d: RAVE draw context %dx%d at %ld,%ld, %s, %s textures", info->width, info->height,
                   (long)rect.left, (long)rect.top, g_bD6ZBuffer ? "z-buffer" : "no z-buffer",
                   g_bD6CanCL8 ? "palettized" : "16-bit");
    return TRUE;
}

void D6FrameDestroy(void)
{
    if (g_pD6Context != NULL) {
        QADrawContextDelete(g_pD6Context);
        ThiefShellHardwareDisplay(FALSE);
    }
    g_pD6Context = NULL;
    g_pD6Engine = NULL;
}

// cD6Renderer::StartFrame
void D6FrameStart(void)
{
    memset(&lgd3d_stats, 0, sizeof(lgd3d_stats));
    QARenderStart(g_pD6Context, NULL, NULL);
}

// cD6Renderer::EndFrame; the buffers swap here.
void D6FrameEnd(void)
{
    QARenderEnd(g_pD6Context, NULL);
}

// Port: the back buffer's picture, before D6FrameEnd. Reading video
// memory is slow (about 13 MB/s on the PowerBook): screenshots only.
int lgd3d_read_frame(ushort *pixels, int pitch, int rgb555)
{
    TQAPixelBuffer buffer;
    int x, y;

    if (g_pD6Context == NULL)
        return FALSE;
    QASync(g_pD6Context);
    if (QAAccessDrawBuffer(g_pD6Context, &buffer) != kQANoErr)
        return FALSE;
    for (y = 0; y < g_nD6Height && y < buffer.height; ++y) {
        const uchar *from = (const uchar *)buffer.baseAddr + y * buffer.rowBytes;
        ushort *to = (ushort *)((uchar *)pixels + y * pitch);

        for (x = 0; x < g_nD6Width && x < buffer.width; ++x) {
            unsigned r, g, b;

            if (buffer.pixelType == kQAPixel_RGB32 || buffer.pixelType == kQAPixel_ARGB32) {
                r = from[x * 4 + 1] >> 3;
                g = from[x * 4 + 2] >> 2;
                b = from[x * 4 + 3] >> 3;
            } else {
                unsigned p = *(const ushort *)(from + x * 2);

                if (buffer.pixelType == kQAPixel_RGB16_565) {
                    r = p >> 11 & 31;
                    g = p >> 5 & 63;
                } else {
                    r = p >> 10 & 31;
                    g = (p >> 5 & 31) << 1 | (p >> 9 & 1);
                }
                b = p & 31;
            }
            to[x] = rgb555 ? (ushort)(r << 10 | (g >> 1) << 5 | b) : (ushort)(r << 11 | g << 5 | b);
        }
    }
    QAAccessDrawBufferEnd(g_pD6Context, NULL);
    return TRUE;
}
