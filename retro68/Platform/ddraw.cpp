// Thief PPC: software DirectDraw (see ddraw.h). One DirectDraw object;
// surfaces in memory as RGB565 or RGB555 (the Mac screen's format) or, in
// an 8-bit display mode, as palette indices. An 8-bit primary keeps its
// own memory; presenting turns its changed areas into the shell's 16-bit
// window buffer through the primary's palette. Semantics follow DirectX 6
// as the game uses it: Blt with colour fill, source colour key and
// (nearest) stretch, BltFast, Lock/Unlock, colour keys, clippers,
// palettes (used by 8-bit primaries only). Destination rectangles are clipped to the surface;
// DirectDraw would refuse them without a clipper, but the game's Blt
// wrappers retry until success, so an error would hang where the original
// never got one.

#include <stdlib.h>
#include <stddef.h>
#include <string.h>

#include "ddraw.h"
#include "thief_platform.h"
#include "thief_prof.h"
#include "thief_copy.h"

extern "C" void ThiefSetScreenSize(unsigned int width, unsigned int height);

const IID IID_IDirectDraw = {0x6C14DB80, 0xA733, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
const IID IID_IDirectDraw2 = {0xB3A6F3E0, 0x2B43, 0x11CF, {0xA2, 0xDE, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56}};
const IID IID_IDirectDraw4 = {0x9C59509A, 0x39BD, 0x11D1, {0x8C, 0x4A, 0x00, 0xC0, 0x4F, 0xD9, 0x30, 0xC5}};
const IID IID_IDirectDrawSurface = {0x6C14DB81, 0xA733, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
const IID IID_IDirectDraw7 = {0x15E65EC0, 0x3B9C, 0x11D2, {0xB9, 0x2F, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B}};
const IID IID_IDirectDrawSurface7 = {0x06675A80, 0x3B9B, 0x11D2, {0xB9, 0x2F, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B}};
const IID IID_IDirectDrawSurface2 = {0x57805885, 0x6EEC, 0x11CF, {0x94, 0x41, 0xA8, 0x23, 0x03, 0xC1, 0x0E, 0x27}};

ThiefDDPresentProc gpThiefDDPresent;
ThiefDDModeProc gpThiefDDSetMode;
ThiefDDPrimaryMemoryProc gpThiefDDPrimaryMemory;
static bool s_bRGB555;

extern "C" void ThiefDDrawSetRGB555(int rgb555)
{
    s_bRGB555 = rgb555 != 0;
}

extern "C" int ThiefDDrawIsRGB555(void)
{
    return s_bRGB555;
}

static bool SameIID(REFIID a, const IID &b)
{
    return memcmp(a, &b, sizeof(IID)) == 0;
}

#define LOG_ONCE(text)                       \
    do {                                     \
        static int logged;                   \
        if (!logged) {                       \
            logged = 1;                      \
            ThiefLog("ddraw: %s", text);      \
        }                                    \
    } while (0)

// ---------------------------------------------------------------------------
// Primary surface bookkeeping

#define MAX_DIRTY 64

class Surface;
class Surface7;
class DirectDraw7;
static Surface *s_pPrimary;
static Surface *s_pShownSample; // the stream sample whose memory is in the primary
static RECT s_aDirty[MAX_DIRTY];
static unsigned s_nDirty;
static bool s_bAllDirty;
// The palette of an 8-bit primary and its colours in the screen format.
static IDirectDrawPalette *s_pShownPalette;
static bool s_bPaletteChanged;
static unsigned short s_aPaletteColours[256];

static void AddDirty(const RECT &rect)
{
    if (s_bAllDirty || rect.right <= rect.left || rect.bottom <= rect.top)
        return;
    if (s_nDirty == MAX_DIRTY) {
        s_bAllDirty = true;
        return;
    }
    s_aDirty[s_nDirty++] = rect;
}

// ---------------------------------------------------------------------------
// Palette and clipper

class Palette : public IDirectDrawPalette
{
public:
    // Virtual destructors go after the interface methods in the vtable,
    // so the COM layout stays intact.
    Palette() : m_nRefs(1) { memset(m_aEntries, 0, sizeof(m_aEntries)); }
    virtual ~Palette() {}
    HRESULT QueryInterface(REFIID, void **object) { *object = NULL; return E_NOINTERFACE; }
    ULONG AddRef() { return ++m_nRefs; }
    ULONG Release()
    {
        ULONG refs = --m_nRefs;
        if (refs == 0)
            delete this;
        return refs;
    }
    HRESULT GetCaps(LPDWORD caps) { *caps = DDPCAPS_8BIT | DDPCAPS_ALLOW256; return DD_OK; }
    HRESULT GetEntries(DWORD, DWORD base, DWORD count, LPPALETTEENTRY entries)
    {
        if (base + count > 256)
            return DDERR_INVALIDPARAMS;
        memcpy(entries, m_aEntries + base, count * sizeof(PALETTEENTRY));
        return DD_OK;
    }
    HRESULT Initialize(IDirectDraw2 *, DWORD, LPPALETTEENTRY) { return DD_OK; }
    HRESULT SetEntries(DWORD, DWORD start, DWORD count, LPPALETTEENTRY entries)
    {
        if (start + count > 256)
            return DDERR_INVALIDPARAMS;
        memcpy(m_aEntries + start, entries, count * sizeof(PALETTEENTRY));
        if (this == s_pShownPalette) {
            s_bPaletteChanged = true;
            s_bAllDirty = true;
        }
        return DD_OK;
    }

    ULONG m_nRefs;
    PALETTEENTRY m_aEntries[256];
};

class Clipper : public IDirectDrawClipper
{
public:
    Clipper() : m_nRefs(1), m_hWnd(NULL) {}
    virtual ~Clipper() {}
    HRESULT QueryInterface(REFIID, void **object) { *object = NULL; return E_NOINTERFACE; }
    ULONG AddRef() { return ++m_nRefs; }
    ULONG Release()
    {
        ULONG refs = --m_nRefs;
        if (refs == 0)
            delete this;
        return refs;
    }
    HRESULT GetClipList(LPRECT, LPRGNDATA, LPDWORD) { return DDERR_UNSUPPORTED; }
    HRESULT GetHWnd(HWND *window) { *window = m_hWnd; return DD_OK; }
    HRESULT Initialize(IDirectDraw2 *, DWORD) { return DD_OK; }
    HRESULT IsClipListChanged(BOOL *changed) { *changed = FALSE; return DD_OK; }
    HRESULT SetClipList(LPRGNDATA, DWORD) { return DDERR_UNSUPPORTED; }
    HRESULT SetHWnd(DWORD, HWND window) { m_hWnd = window; return DD_OK; }

    ULONG m_nRefs;
    HWND m_hWnd;
};

// ---------------------------------------------------------------------------
// Surfaces

class Surface : public IDirectDrawSurface
{
public:
    Surface(DWORD width, DWORD height, DWORD caps, DWORD bpp = 16)
        : m_nRefs(1), m_nWidth(width), m_nHeight(height), m_nCaps(caps), m_nBpp(bpp), m_bHasKey(false),
          m_bExternal(false), m_bStreamSample(false), m_pClipper(NULL), m_pPalette(NULL), m_pBack(NULL),
          m_p7(NULL), m_pShadow(NULL), m_nShadowPitch(0), m_bShadowExternal(false)
    {
        unsigned int pitch;
        // A plain 16-bit primary draws straight into the shell's window
        // buffer; the primary of a flip chain (DDSCAPS_FLIP) swaps its
        // memory with the back buffer at every Flip, so it keeps memory of
        // its own. An 8-bit primary keeps its own memory and uses the
        // window buffer as its 16-bit shadow.
        void *shared = (caps & DDSCAPS_PRIMARYSURFACE) && (!(caps & DDSCAPS_FLIP) || bpp == 8) &&
                               gpThiefDDPrimaryMemory
                           ? gpThiefDDPrimaryMemory(width, height, &pitch)
                           : NULL;
        if (bpp == 8) {
            if (caps & DDSCAPS_PRIMARYSURFACE) {
                if (shared != NULL) {
                    m_pShadow = (unsigned char *)shared;
                    m_nShadowPitch = pitch;
                    m_bShadowExternal = true;
                } else {
                    m_nShadowPitch = (width * 2 + 3) & ~3UL;
                    m_pShadow = (unsigned char *)malloc((size_t)m_nShadowPitch * (height ? height : 1));
                }
                if (m_pShadow != NULL)
                    memset(m_pShadow, 0, (size_t)m_nShadowPitch * height);
            }
            m_nPitch = (width + 3) & ~3UL;
            m_pPixels = (unsigned char *)calloc(m_nPitch, height ? height : 1);
        } else if (shared != NULL) {
            // The shell's window buffer (see ddraw.h); a new primary is
            // cleared as calloc would.
            m_nPitch = pitch;
            m_pPixels = (unsigned char *)shared;
            m_bExternal = true;
            memset(m_pPixels, 0, (size_t)m_nPitch * height);
        } else {
            m_nPitch = (width * 2 + 3) & ~3UL;
            m_pPixels = (unsigned char *)calloc(m_nPitch, height ? height : 1);
        }
        m_Key.dwColorSpaceLowValue = m_Key.dwColorSpaceHighValue = 0;
    }
    virtual ~Surface();

    bool IsPrimary() const { return (m_nCaps & DDSCAPS_PRIMARYSURFACE) != 0; }
    unsigned short *Row(LONG y) { return (unsigned short *)(m_pPixels + (DWORD)y * m_nPitch); }
    unsigned char *Row8(LONG y) { return m_pPixels + (DWORD)y * m_nPitch; }

    HRESULT QueryInterface(REFIID iid, void **object)
    {
        if (SameIID(iid, IID_IDirectDrawSurface) || SameIID(iid, IID_IDirectDrawSurface2)) {
            AddRef();
            *object = this;
            return DD_OK;
        }
        if (SameIID(iid, IID_IDirectDrawSurface7)) {
            *object = Interface7();
            return DD_OK;
        }
        *object = NULL;
        return E_NOINTERFACE;
    }
    IDirectDrawSurface7 *Interface7();  // the IDirectDrawSurface7 face, AddRef'ed
    // DirectDraw counts references per interface; the game releases the
    // IDirectDrawSurface and the IDirectDrawSurface2 pointer each until 0
    // (DDSurface_Release). Both are this object here, so the pixels go at
    // the first 0 and the object stays as an inert shell for the second.
    ULONG AddRef() { return ++m_nRefs; }
    ULONG Release()
    {
        if (m_nRefs == 0)
            return 0;
        ULONG refs = --m_nRefs;
        if (refs == 0)
            Destroy();
        return refs;
    }
    // A stream sample's memory becomes the region of the primary at (x, y).
    void ShowIn(Surface *primary, LONG x, LONG y)
    {
        if (!m_bExternal)
            free(m_pPixels);
        m_pPixels = (unsigned char *)primary->Row(y) + x * 2;
        m_nPitch = primary->m_nPitch;
        m_bExternal = true;
        s_pShownSample = this;
    }
    void Destroy()
    {
        if (s_pShownSample == this)
            s_pShownSample = NULL;
        if (s_pPrimary == this) {
            s_pPrimary = NULL;
            s_pShownPalette = NULL;
            // A sample still showing in it gets memory of its own again.
            if (s_pShownSample != NULL) {
                Surface *sample = s_pShownSample;
                sample->m_nPitch = (sample->m_nWidth * 2 + 3) & ~3UL;
                sample->m_pPixels = (unsigned char *)calloc(sample->m_nPitch, sample->m_nHeight);
                sample->m_bExternal = false;
                s_pShownSample = NULL;
            }
        }
        if (m_pClipper)
            m_pClipper->Release();
        if (m_pPalette)
            m_pPalette->Release();
        if (m_pBack)
            m_pBack->Release();
        m_pBack = NULL;
        if (!m_bExternal)
            free(m_pPixels);
        if (!m_bShadowExternal)
            free(m_pShadow);
        m_pShadow = NULL;
        m_pClipper = NULL;
        m_pPalette = NULL;
        m_pPixels = NULL;
    }

    HRESULT AddAttachedSurface(IDirectDrawSurface2 *) { return DDERR_UNSUPPORTED; }
    HRESULT AddOverlayDirtyRect(LPRECT) { return DDERR_UNSUPPORTED; }
    HRESULT Blt(LPRECT destRect, IDirectDrawSurface2 *source, LPRECT sourceRect, DWORD flags, LPDDBLTFX fx);
    HRESULT BltBatch(void *, DWORD, DWORD) { return DDERR_UNSUPPORTED; }
    HRESULT BltFast(DWORD x, DWORD y, IDirectDrawSurface2 *source, LPRECT sourceRect, DWORD flags);
    HRESULT DeleteAttachedSurface(DWORD, IDirectDrawSurface2 *) { return DDERR_UNSUPPORTED; }
    HRESULT EnumAttachedSurfaces(LPVOID, void *) { return DDERR_UNSUPPORTED; }
    HRESULT EnumOverlayZOrders(DWORD, LPVOID, void *) { return DDERR_UNSUPPORTED; }
    HRESULT Flip(IDirectDrawSurface2 *, DWORD);
    HRESULT GetAttachedSurface(LPDDSCAPS caps, IDirectDrawSurface2 **surface)
    {
        if (m_pBack != NULL && caps != NULL && (caps->dwCaps & DDSCAPS_BACKBUFFER)) {
            m_pBack->AddRef();
            *surface = m_pBack;
            return DD_OK;
        }
        *surface = NULL;
        return DDERR_NOTFOUND;
    }
    HRESULT GetBltStatus(DWORD) { return DD_OK; }
    HRESULT GetCaps(LPDDSCAPS caps) { caps->dwCaps = m_nCaps; return DD_OK; }
    HRESULT GetClipper(IDirectDrawClipper **clipper)
    {
        *clipper = m_pClipper;
        if (m_pClipper == NULL)
            return DDERR_NOCLIPPERATTACHED;
        m_pClipper->AddRef();
        return DD_OK;
    }
    HRESULT GetColorKey(DWORD flags, LPDDCOLORKEY key)
    {
        if (!(flags & DDCKEY_SRCBLT) || !m_bHasKey)
            return DDERR_INVALIDPARAMS;
        *key = m_Key;
        return DD_OK;
    }
    // GDI on the surface's pixels (gdi_text.c), as GuiEngine2 draws its
    // texts; the DC lives until ReleaseDC.
    HRESULT GetDC(HDC *dc)
    {
        if (m_nBpp != 16) {
            LOG_ONCE("GetDC on an 8-bit surface not supported");
            *dc = NULL;
            return DDERR_UNSUPPORTED;
        }
        *dc = ThiefGdiCreateSurfaceDC(m_pPixels, (LONG)m_nPitch, (LONG)m_nWidth, (LONG)m_nHeight);
        if (*dc == NULL)
            return DDERR_OUTOFMEMORY;
        if (IsPrimary())
            s_bAllDirty = true;
        return DD_OK;
    }
    HRESULT GetFlipStatus(DWORD) { return DD_OK; }
    HRESULT GetOverlayPosition(LPLONG, LPLONG) { return DDERR_UNSUPPORTED; }
    HRESULT GetPalette(IDirectDrawPalette **palette)
    {
        *palette = m_pPalette;
        if (m_pPalette == NULL)
            return DDERR_NOPALETTEATTACHED;
        m_pPalette->AddRef();
        return DD_OK;
    }
    HRESULT GetPixelFormat(LPDDPIXELFORMAT format)
    {
        memset(format, 0, sizeof(*format));
        format->dwSize = sizeof(*format);
        if (m_nBpp == 8) {
            format->dwFlags = DDPF_PALETTEINDEXED8 | DDPF_RGB;
            format->dwRGBBitCount = 8;
            return DD_OK;
        }
        format->dwFlags = DDPF_RGB;
        format->dwRGBBitCount = 16;
        format->dwRBitMask = s_bRGB555 ? 0x7C00 : 0xF800;
        format->dwGBitMask = s_bRGB555 ? 0x03E0 : 0x07E0;
        format->dwBBitMask = 0x001F;
        return DD_OK;
    }
    HRESULT GetSurfaceDesc(LPDDSURFACEDESC desc)
    {
        Describe(desc);
        return DD_OK;
    }
    HRESULT Initialize(IDirectDraw2 *, LPDDSURFACEDESC) { return DD_OK; }
    HRESULT IsLost() { return DD_OK; }
    HRESULT Lock(LPRECT rect, LPDDSURFACEDESC desc, DWORD, HANDLE)
    {
        Describe(desc);
        if (rect != NULL)
            desc->lpSurface = Row8(rect->top) + rect->left * (LONG)(m_nBpp / 8);
        if (IsPrimary()) {
            if (rect)
                AddDirty(*rect);
            else
                s_bAllDirty = true;
        }
        return DD_OK;
    }
    HRESULT ReleaseDC(HDC dc)
    {
        ThiefGdiDeleteSurfaceDC(dc);
        return DD_OK;
    }
    HRESULT Restore() { return DD_OK; }
    HRESULT SetClipper(IDirectDrawClipper *clipper)
    {
        if (clipper)
            clipper->AddRef();
        if (m_pClipper)
            m_pClipper->Release();
        m_pClipper = clipper;
        return DD_OK;
    }
    HRESULT SetColorKey(DWORD flags, LPDDCOLORKEY key)
    {
        if (!(flags & DDCKEY_SRCBLT)) {
            LOG_ONCE("only source colour keys are supported");
            return DDERR_UNSUPPORTED;
        }
        m_bHasKey = key != NULL;
        if (key)
            m_Key = *key;
        return DD_OK;
    }
    HRESULT SetOverlayPosition(LONG, LONG) { return DDERR_UNSUPPORTED; }
    HRESULT SetPalette(IDirectDrawPalette *palette)
    {
        if (palette)
            palette->AddRef();
        if (m_pPalette)
            m_pPalette->Release();
        m_pPalette = palette;
        if (IsPrimary()) {
            s_pShownPalette = palette;
            s_bPaletteChanged = true;
            s_bAllDirty = true;
        }
        return DD_OK;
    }
    HRESULT Unlock(LPVOID) { return DD_OK; }
    HRESULT UpdateOverlay(LPRECT, IDirectDrawSurface2 *, LPRECT, DWORD, void *) { return DDERR_UNSUPPORTED; }
    HRESULT UpdateOverlayDisplay(DWORD) { return DDERR_UNSUPPORTED; }
    HRESULT UpdateOverlayZOrder(DWORD, IDirectDrawSurface2 *) { return DDERR_UNSUPPORTED; }
    HRESULT GetDDInterface(LPVOID *) { return DDERR_UNSUPPORTED; }
    HRESULT PageLock(DWORD) { return DD_OK; }
    HRESULT PageUnlock(DWORD) { return DD_OK; }

    void Describe(LPDDSURFACEDESC desc)
    {
        memset(desc, 0, sizeof(*desc));
        desc->dwSize = sizeof(*desc);
        desc->dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT |
                        (m_bHasKey ? DDSD_CKSRCBLT : 0);
        desc->dwWidth = m_nWidth;
        desc->dwHeight = m_nHeight;
        desc->lPitch = (LONG)m_nPitch;
        desc->lpSurface = m_pPixels;
        desc->ddckCKSrcBlt = m_Key;
        GetPixelFormat(&desc->ddpfPixelFormat);
        desc->ddsCaps.dwCaps = m_nCaps;
    }

    ULONG m_nRefs;
    DWORD m_nWidth, m_nHeight, m_nPitch, m_nCaps;
    DWORD m_nBpp;         // 16, or 8 (palette indices)
    unsigned char *m_pPixels;
    bool m_bHasKey;
    bool m_bExternal;     // m_pPixels belong to someone else (shell, primary)
    bool m_bStreamSample; // a movie sample (ThiefDDrawMarkStreamSample)
    DDCOLORKEY m_Key;
    IDirectDrawClipper *m_pClipper;
    IDirectDrawPalette *m_pPalette;
    Surface *m_pBack;     // flip chain: the back buffer of a primary
    Surface7 *m_p7;       // the IDirectDrawSurface7 face (created on demand)
    unsigned char *m_pShadow; // 8-bit primary: the picture in the screen format
    DWORD m_nShadowPitch;
    bool m_bShadowExternal;   // the shadow is the shell's window buffer
};

// A flip chain's Flip exchanges front and back buffer, as DirectDraw does,
// so the game finds the previous front picture in the back buffer
// afterwards. Only the pointers change (no pixel is copied; the primary of
// a flip chain has memory of its own, see the constructor); presenting then
// copies the changed areas of the new front buffer into the window.
HRESULT Surface::Flip(IDirectDrawSurface2 *, DWORD)
{
    unsigned char *pixels;
    DWORD pitch;

    if (m_pBack == NULL) {
        LOG_ONCE("Flip without back buffer");
        return DDERR_NOTFLIPPABLE;
    }
    pixels = m_pPixels;
    pitch = m_nPitch;
    m_pPixels = m_pBack->m_pPixels;
    m_nPitch = m_pBack->m_nPitch;
    m_pBack->m_pPixels = pixels;
    m_pBack->m_nPitch = pitch;
    if (IsPrimary())
        s_bAllDirty = true;
    return DD_OK;
}

// Clips dest (and the matching part of an unscaled source) to the surface.
static bool ClipCopy(Surface *dest, RECT &d, RECT &s, bool scaled)
{
    LONG w = (LONG)dest->m_nWidth, h = (LONG)dest->m_nHeight;

    if (d.left >= d.right || d.top >= d.bottom)
        return false;
    if (d.left < 0 || d.top < 0 || d.right > w || d.bottom > h) {
        LOG_ONCE("destination clipped to the surface");
        if (scaled) {
            // Nearest scaling: keep the mapping by moving the source edges.
            LONG dw = d.right - d.left, dh = d.bottom - d.top, sw = s.right - s.left, sh = s.bottom - s.top;
            if (d.left < 0) { s.left += (-d.left) * sw / dw; d.left = 0; }
            if (d.top < 0) { s.top += (-d.top) * sh / dh; d.top = 0; }
            if (d.right > w) { s.right -= (d.right - w) * sw / dw; d.right = w; }
            if (d.bottom > h) { s.bottom -= (d.bottom - h) * sh / dh; d.bottom = h; }
        } else {
            if (d.left < 0) { s.left -= d.left; d.left = 0; }
            if (d.top < 0) { s.top -= d.top; d.top = 0; }
            if (d.right > w) { s.right -= d.right - w; d.right = w; }
            if (d.bottom > h) { s.bottom -= d.bottom - h; d.bottom = h; }
        }
    }
    return d.left < d.right && d.top < d.bottom && s.left < s.right && s.top < s.bottom;
}

/* A row through the colour key. Two pixels at a time where both rows
   share their alignment: a word without the key is copied whole (the GUI
   layers are mostly opaque). */
static void CopyKeyedRow(unsigned short *to, const unsigned short *from, LONG width, unsigned short key)
{
    LONG x = 0;

    if ((((size_t)to ^ (size_t)from) & 3) == 0) {
        if (((size_t)to & 3) != 0 && width > 0) {
            if (from[0] != key)
                to[0] = from[0];
            x = 1;
        }
        const unsigned int *from2 = (const unsigned int *)(from + x);
        unsigned int *to2 = (unsigned int *)(to + x);
        LONG pairs = (width - x) / 2;

        for (LONG i = 0; i < pairs; i++) {
            unsigned int pair = from2[i];
            unsigned short first = (unsigned short)(pair >> 16), second = (unsigned short)pair;

            if (first != key && second != key) {
                to2[i] = pair;
            } else {
                const unsigned short *f = (const unsigned short *)&from2[i];
                unsigned short *t = (unsigned short *)&to2[i];

                if (f[0] != key)
                    t[0] = f[0];
                if (f[1] != key)
                    t[1] = f[1];
            }
        }
        x += pairs * 2;
    }
    for (; x < width; x++)
        if (from[x] != key)
            to[x] = from[x];
}

static void Copy8(Surface *dest, const RECT &d, Surface *source, const RECT &s, bool key)
{
    LONG width = d.right - d.left, height = d.bottom - d.top;
    unsigned char keyValue = (unsigned char)source->m_Key.dwColorSpaceLowValue;
    bool sameScale = width == s.right - s.left && height == s.bottom - s.top;
    bool upward = dest == source && d.top > s.top;

    for (LONG i = 0; i < height; i++) {
        LONG row = upward ? height - 1 - i : i;
        unsigned char *to = dest->Row8(d.top + row) + d.left;

        if (sameScale) {
            const unsigned char *from = source->Row8(s.top + row) + s.left;

            if (!key && dest != source) {
                ThiefCopyPixels(to, from, (size_t)width);
            } else if (!key) {
                memmove(to, from, (size_t)width);
            } else {
                for (LONG x = 0; x < width; x++)
                    if (from[x] != keyValue)
                        to[x] = from[x];
            }
        } else {
            const unsigned char *from = source->Row8(s.top + row * (s.bottom - s.top) / height);

            for (LONG x = 0; x < width; x++) {
                unsigned char pixel = from[s.left + x * (s.right - s.left) / width];
                if (!key || pixel != keyValue)
                    to[x] = pixel;
            }
        }
    }
}

static void Copy(Surface *dest, const RECT &d, Surface *source, const RECT &s, bool key)
{
    if (dest->m_nBpp == 8) {
        Copy8(dest, d, source, s, key);
        return;
    }
    LONG width = d.right - d.left, height = d.bottom - d.top;
    unsigned short keyValue = (unsigned short)source->m_Key.dwColorSpaceLowValue;
    bool sameScale = width == s.right - s.left && height == s.bottom - s.top;
    // Overlapping copies inside one surface go bottom-up where needed.
    bool upward = dest == source && d.top > s.top;

    // A stream sample copied to where it already lies (ShowIn).
    if (!key && sameScale && dest != source && dest->m_nPitch == source->m_nPitch &&
        dest->Row(d.top) + d.left == source->Row(s.top) + s.left)
        return;
    for (LONG i = 0; i < height; i++) {
        LONG row = upward ? height - 1 - i : i;
        unsigned short *to = dest->Row(d.top + row) + d.left;
        if (sameScale) {
            const unsigned short *from = source->Row(s.top + row) + s.left;
            if (!key && dest != source) {
                ThiefCopyPixels(to, from, (size_t)width * 2);
            } else if (!key) {
                memmove(to, from, (size_t)width * 2);
            } else {
                CopyKeyedRow(to, from, width, keyValue);
            }
        } else {
            LONG sy = s.top + row * (s.bottom - s.top) / height;
            const unsigned short *from = source->Row(sy);
            for (LONG x = 0; x < width; x++) {
                unsigned short pixel = from[s.left + x * (s.right - s.left) / width];
                if (!key || pixel != keyValue)
                    to[x] = pixel;
            }
        }
    }
}

HRESULT Surface::Blt(LPRECT destRect, IDirectDrawSurface2 *source, LPRECT sourceRect, DWORD flags, LPDDBLTFX fx)
{
    ThiefProfScope zone(THIEF_PROF_BLIT);
    RECT d, s;

    if (destRect) {
        d = *destRect;
    } else {
        d.left = d.top = 0;
        d.right = (LONG)m_nWidth;
        d.bottom = (LONG)m_nHeight;
    }
    if (flags & DDBLT_COLORFILL) {
        if (fx == NULL)
            return DDERR_INVALIDPARAMS;
        s = d;
        if (!ClipCopy(this, d, s, false))
            return DD_OK;
        if (m_nBpp == 8) {
            for (LONG y = d.top; y < d.bottom; y++)
                memset(Row8(y) + d.left, (int)(fx->dwFillColor & 0xFF), (size_t)(d.right - d.left));
            if (IsPrimary())
                AddDirty(d);
            return DD_OK;
        }
        unsigned short color = (unsigned short)fx->dwFillColor;
        for (LONG y = d.top; y < d.bottom; y++) {
            unsigned short *to = Row(y) + d.left;
            for (LONG x = d.left; x < d.right; x++)
                *to++ = color;
        }
    } else {
        Surface *from = static_cast<Surface *>(source);
        if (from == NULL)
            return DDERR_INVALIDPARAMS;
        if (from->m_nBpp != m_nBpp) {
            LOG_ONCE("Blt between 8- and 16-bit surfaces not supported");
            return DDERR_UNSUPPORTED;
        }
        if (flags & ~(DDBLT_WAIT | DDBLT_KEYSRC))
            LOG_ONCE("Blt flags beyond WAIT/KEYSRC/COLORFILL ignored");
        if (sourceRect) {
            s = *sourceRect;
        } else {
            s.left = s.top = 0;
            s.right = (LONG)from->m_nWidth;
            s.bottom = (LONG)from->m_nHeight;
        }
        if (s.left < 0 || s.top < 0 || s.right > (LONG)from->m_nWidth || s.bottom > (LONG)from->m_nHeight)
            return DDERR_INVALIDRECT;
        bool scaled = d.right - d.left != s.right - s.left || d.bottom - d.top != s.bottom - s.top;
        if (!ClipCopy(this, d, s, scaled))
            return DD_OK;
        Copy(this, d, from, s, (flags & DDBLT_KEYSRC) && from->m_bHasKey);
        // A whole movie sample shown unscaled: from now on it is decoded
        // in place (see ThiefDDrawMarkStreamSample).
        if (from->m_bStreamSample && !from->m_bExternal && IsPrimary() && m_nBpp == 16 && !scaled && s.left == 0 && s.top == 0 &&
            s.right == (LONG)from->m_nWidth && s.bottom == (LONG)from->m_nHeight &&
            d.right - d.left == s.right && d.bottom - d.top == s.bottom)
            from->ShowIn(this, d.left, d.top);
    }
    if (IsPrimary())
        AddDirty(d);
    return DD_OK;
}

HRESULT Surface::BltFast(DWORD x, DWORD y, IDirectDrawSurface2 *source, LPRECT sourceRect, DWORD flags)
{
    ThiefProfScope zone(THIEF_PROF_BLIT);
    Surface *from = static_cast<Surface *>(source);
    RECT d, s;

    if (from == NULL)
        return DDERR_INVALIDPARAMS;
    if (from->m_nBpp != m_nBpp) {
        LOG_ONCE("BltFast between 8- and 16-bit surfaces not supported");
        return DDERR_UNSUPPORTED;
    }
    if (sourceRect) {
        s = *sourceRect;
    } else {
        s.left = s.top = 0;
        s.right = (LONG)from->m_nWidth;
        s.bottom = (LONG)from->m_nHeight;
    }
    if (s.left < 0 || s.top < 0 || s.right > (LONG)from->m_nWidth || s.bottom > (LONG)from->m_nHeight)
        return DDERR_INVALIDRECT;
    if (flags & DDBLTFAST_DESTCOLORKEY)
        LOG_ONCE("BltFast destination colour key not supported");
    d.left = (LONG)x;
    d.top = (LONG)y;
    d.right = d.left + (s.right - s.left);
    d.bottom = d.top + (s.bottom - s.top);
    if (!ClipCopy(this, d, s, false))
        return DD_OK;
    Copy(this, d, from, s, (flags & DDBLTFAST_SRCCOLORKEY) && from->m_bHasKey);
    if (IsPrimary())
        AddDirty(d);
    return DD_OK;
}

// ---------------------------------------------------------------------------
// DirectDraw

class DirectDraw : public IDirectDraw2
{
public:
    DirectDraw() : m_nRefs(1), m_nWidth(640), m_nHeight(480), m_nBpp(16), m_nCooperation(0), m_p7(NULL) {}
    virtual ~DirectDraw();
    IDirectDraw7 *Interface7();  // the IDirectDraw7 face, AddRef'ed

    HRESULT QueryInterface(REFIID iid, void **object)
    {
        // IDirectDraw4 has another vtable; the game only releases it.
        if (SameIID(iid, IID_IDirectDraw) || SameIID(iid, IID_IDirectDraw2) || SameIID(iid, IID_IDirectDraw4)) {
            AddRef();
            *object = this;
            return DD_OK;
        }
        if (SameIID(iid, IID_IDirectDraw7)) {
            *object = Interface7();
            return DD_OK;
        }
        *object = NULL;
        return E_NOINTERFACE;
    }
    ULONG AddRef() { return ++m_nRefs; }
    ULONG Release()
    {
        ULONG refs = --m_nRefs;
        if (refs == 0)
            delete this;
        return refs;
    }
    HRESULT Compact() { return DD_OK; }
    HRESULT CreateClipper(DWORD, IDirectDrawClipper **clipper, IUnknown *)
    {
        *clipper = new Clipper;
        return DD_OK;
    }
    HRESULT CreatePalette(DWORD, LPPALETTEENTRY entries, IDirectDrawPalette **palette, IUnknown *)
    {
        Palette *created = new Palette;
        if (entries)
            created->SetEntries(0, 0, 256, entries);
        *palette = created;
        return DD_OK;
    }
    HRESULT CreateSurface(LPDDSURFACEDESC desc, IDirectDrawSurface **surface, IUnknown *)
    {
        DWORD caps = (desc->dwFlags & DDSD_CAPS) ? desc->ddsCaps.dwCaps : 0;
        DWORD width, height;
        // The display mode's depth unless the surface asks for its own.
        DWORD bpp = m_nBpp;

        if (caps & DDSCAPS_PRIMARYSURFACE) {
            if (s_pPrimary != NULL)
                return DDERR_GENERIC;
            width = m_nWidth;
            height = m_nHeight;
            if ((desc->dwFlags & DDSD_BACKBUFFERCOUNT) && desc->dwBackBufferCount > 1)
                LOG_ONCE("flip chains with more than one back buffer are reduced to one");
        } else {
            if ((desc->dwFlags & (DDSD_WIDTH | DDSD_HEIGHT)) != (DDSD_WIDTH | DDSD_HEIGHT))
                return DDERR_INVALIDPARAMS;
            width = desc->dwWidth;
            height = desc->dwHeight;
            if (desc->dwFlags & DDSD_PIXELFORMAT) {
                bpp = desc->ddpfPixelFormat.dwRGBBitCount;
                if (bpp != 8 && bpp != 16) {
                    ThiefLogAlways("ddraw: %lu-bit surface refused", (unsigned long)bpp);
                    return DDERR_INVALIDPIXELFORMAT;
                }
            }
            if (!(caps & DDSCAPS_VIDEOMEMORY))
                caps |= DDSCAPS_SYSTEMMEMORY;
        }
        Surface *created = new Surface(width, height, caps, bpp);
        if (created->m_pPixels == NULL) {
            delete created;
            return DDERR_OUTOFMEMORY;
        }
        if (desc->dwFlags & DDSD_CKSRCBLT)
            created->SetColorKey(DDCKEY_SRCBLT, &desc->ddckCKSrcBlt);
        if (caps & DDSCAPS_PRIMARYSURFACE) {
            s_pPrimary = created;
            s_bAllDirty = true;
            if ((desc->dwFlags & DDSD_BACKBUFFERCOUNT) && desc->dwBackBufferCount > 0) {
                created->m_pBack = new Surface(width, height, DDSCAPS_BACKBUFFER | DDSCAPS_FLIP | DDSCAPS_COMPLEX |
                                                                  DDSCAPS_SYSTEMMEMORY, bpp);
                if (created->m_pBack->m_pPixels == NULL) {
                    created->Release();
                    return DDERR_OUTOFMEMORY;
                }
            }
        }
        ThiefLog("ddraw: surface %lux%lux%lu caps 0x%lx", (unsigned long)width, (unsigned long)height,
                (unsigned long)bpp, (unsigned long)caps);
        *surface = created;
        return DD_OK;
    }
    HRESULT DuplicateSurface(IDirectDrawSurface *, IDirectDrawSurface **) { return DDERR_UNSUPPORTED; }
    HRESULT EnumDisplayModes(DWORD, LPDDSURFACEDESC, LPVOID, void *) { return DDERR_UNSUPPORTED; }
    HRESULT EnumSurfaces(DWORD, LPDDSURFACEDESC, LPVOID, void *) { return DDERR_UNSUPPORTED; }
    HRESULT FlipToGDISurface() { return DD_OK; }
    HRESULT GetCaps(LPDDCAPS driverCaps, LPDDCAPS emulatedCaps)
    {
        if (driverCaps) {
            DWORD size = driverCaps->dwSize;
            memset(driverCaps, 0, size);
            driverCaps->dwSize = size;
        }
        if (emulatedCaps) {
            DWORD size = emulatedCaps->dwSize;
            memset(emulatedCaps, 0, size);
            emulatedCaps->dwSize = size;
        }
        return DD_OK;
    }
    HRESULT GetDisplayMode(LPDDSURFACEDESC desc)
    {
        Surface mode(0, 0, 0, m_nBpp);
        mode.Describe(desc);
        desc->dwWidth = m_nWidth;
        desc->dwHeight = m_nHeight;
        desc->lPitch = (LONG)(m_nWidth * m_nBpp / 8);
        desc->lpSurface = NULL;
        return DD_OK;
    }
    HRESULT GetFourCCCodes(LPDWORD count, LPDWORD) { *count = 0; return DD_OK; }
    HRESULT GetGDISurface(IDirectDrawSurface **surface) { *surface = NULL; return DDERR_UNSUPPORTED; }
    HRESULT GetMonitorFrequency(LPDWORD frequency) { *frequency = 60; return DD_OK; }
    HRESULT GetScanLine(LPDWORD line) { *line = 0; return DD_OK; }
    HRESULT GetVerticalBlankStatus(BOOL *inBlank) { *inBlank = FALSE; return DD_OK; }
    HRESULT Initialize(GUID *) { return DD_OK; }
    HRESULT RestoreDisplayMode() { return DD_OK; }
    HRESULT SetCooperativeLevel(HWND, DWORD flags)
    {
        m_nCooperation = flags;
        return DD_OK;
    }
    HRESULT SetDisplayMode(DWORD width, DWORD height, DWORD bpp, DWORD, DWORD)
    {
        if (bpp != 8 && bpp != 16) {
            ThiefLogAlways("ddraw: SetDisplayMode %lux%lux%lu refused (8 or 16 bits only)", (unsigned long)width,
                          (unsigned long)height, (unsigned long)bpp);
            return DDERR_UNSUPPORTED;
        }
        m_nWidth = width;
        m_nHeight = height;
        m_nBpp = bpp;
        ThiefLog("ddraw: display mode %lux%lux%lu", (unsigned long)width, (unsigned long)height, (unsigned long)bpp);
        ThiefSetScreenSize(width, height);
        if (gpThiefDDSetMode)
            gpThiefDDSetMode(width, height);
        return DD_OK;
    }
    HRESULT WaitForVerticalBlank(DWORD, HANDLE) { return DD_OK; }
    HRESULT GetAvailableVidMem(LPDDSCAPS, LPDWORD total, LPDWORD free)
    {
        if (total)
            *total = 4 * 1024 * 1024;
        if (free)
            *free = 4 * 1024 * 1024;
        return DD_OK;
    }

    ULONG m_nRefs;
    DWORD m_nWidth, m_nHeight, m_nBpp, m_nCooperation;
    DirectDraw7 *m_p7;
};

// ---------------------------------------------------------------------
// DirectDraw 7 faces. GfxEngine.dll asks the DirectDraw object for
// IDirectDraw7 and works with IDirectDrawSurface7 throughout; both are thin
// faces of the objects above (one per object, so interface identity holds).
// DDSURFACEDESC2 has DDSURFACEDESC's layout up to +0x68.

static void ToDesc2(const DDSURFACEDESC &desc, LPDDSURFACEDESC2 desc2)
{
    memset(desc2, 0, sizeof(*desc2));
    memcpy(desc2, &desc, offsetof(DDSURFACEDESC, ddsCaps));
    desc2->dwSize = sizeof(*desc2);
    desc2->ddsCaps.dwCaps = desc.ddsCaps.dwCaps;
}

static void FromDesc2(const DDSURFACEDESC2 *desc2, DDSURFACEDESC &desc)
{
    memset(&desc, 0, sizeof(desc));
    memcpy(&desc, desc2, offsetof(DDSURFACEDESC, ddsCaps));
    desc.dwSize = sizeof(desc);
    desc.ddsCaps.dwCaps = desc2->ddsCaps.dwCaps;
}

class Surface7 : public IDirectDrawSurface7
{
public:
    explicit Surface7(Surface *surface) : m_pSurface(surface) {}
    virtual ~Surface7() {}
    static Surface *Of(IDirectDrawSurface7 *face) { return face ? static_cast<Surface7 *>(face)->m_pSurface : NULL; }

    HRESULT QueryInterface(REFIID iid, void **object) { return m_pSurface->QueryInterface(iid, object); }
    ULONG AddRef() { return m_pSurface->AddRef(); }
    ULONG Release() { return m_pSurface->Release(); }

    HRESULT AddAttachedSurface(IDirectDrawSurface7 *) { return DDERR_UNSUPPORTED; }
    HRESULT AddOverlayDirtyRect(LPRECT) { return DDERR_UNSUPPORTED; }
    HRESULT Blt(LPRECT destRect, IDirectDrawSurface7 *source, LPRECT sourceRect, DWORD flags, LPDDBLTFX fx)
    {
        return m_pSurface->Blt(destRect, Of(source), sourceRect, flags, fx);
    }
    HRESULT BltBatch(void *, DWORD, DWORD) { return DDERR_UNSUPPORTED; }
    HRESULT BltFast(DWORD x, DWORD y, IDirectDrawSurface7 *source, LPRECT sourceRect, DWORD flags)
    {
        return m_pSurface->BltFast(x, y, Of(source), sourceRect, flags);
    }
    HRESULT DeleteAttachedSurface(DWORD, IDirectDrawSurface7 *) { return DDERR_UNSUPPORTED; }
    HRESULT EnumAttachedSurfaces(LPVOID, void *) { return DDERR_UNSUPPORTED; }
    HRESULT EnumOverlayZOrders(DWORD, LPVOID, void *) { return DDERR_UNSUPPORTED; }
    HRESULT Flip(IDirectDrawSurface7 *, DWORD flags) { return m_pSurface->Flip(NULL, flags); }
    HRESULT GetAttachedSurface(LPDDSCAPS2 caps, IDirectDrawSurface7 **surface)
    {
        DDSCAPS plain;
        IDirectDrawSurface2 *found = NULL;
        HRESULT result;

        plain.dwCaps = caps ? caps->dwCaps : 0;
        result = m_pSurface->GetAttachedSurface(&plain, &found);
        *surface = NULL;
        if (result == DD_OK) {
            *surface = static_cast<Surface *>(found)->Interface7();
            found->Release();  // Interface7 added its own reference
        }
        return result;
    }
    HRESULT GetBltStatus(DWORD flags) { return m_pSurface->GetBltStatus(flags); }
    HRESULT GetCaps(LPDDSCAPS2 caps)
    {
        memset(caps, 0, sizeof(*caps));
        caps->dwCaps = m_pSurface->m_nCaps;
        return DD_OK;
    }
    HRESULT GetClipper(IDirectDrawClipper **clipper) { return m_pSurface->GetClipper(clipper); }
    HRESULT GetColorKey(DWORD flags, LPDDCOLORKEY key) { return m_pSurface->GetColorKey(flags, key); }
    HRESULT GetDC(HDC *dc) { return m_pSurface->GetDC(dc); }
    HRESULT GetFlipStatus(DWORD flags) { return m_pSurface->GetFlipStatus(flags); }
    HRESULT GetOverlayPosition(LPLONG, LPLONG) { return DDERR_UNSUPPORTED; }
    HRESULT GetPalette(IDirectDrawPalette **palette) { return m_pSurface->GetPalette(palette); }
    HRESULT GetPixelFormat(LPDDPIXELFORMAT format) { return m_pSurface->GetPixelFormat(format); }
    HRESULT GetSurfaceDesc(LPDDSURFACEDESC2 desc2)
    {
        DDSURFACEDESC desc;

        m_pSurface->Describe(&desc);
        ToDesc2(desc, desc2);
        return DD_OK;
    }
    HRESULT Initialize(IDirectDraw7 *, LPDDSURFACEDESC2) { return DD_OK; }
    HRESULT IsLost() { return m_pSurface->IsLost(); }
    HRESULT Lock(LPRECT rect, LPDDSURFACEDESC2 desc2, DWORD flags, HANDLE event)
    {
        DDSURFACEDESC desc;
        HRESULT result = m_pSurface->Lock(rect, &desc, flags, event);

        if (result == DD_OK)
            ToDesc2(desc, desc2);
        return result;
    }
    HRESULT ReleaseDC(HDC dc) { return m_pSurface->ReleaseDC(dc); }
    HRESULT Restore() { return m_pSurface->Restore(); }
    HRESULT SetClipper(IDirectDrawClipper *clipper) { return m_pSurface->SetClipper(clipper); }
    HRESULT SetColorKey(DWORD flags, LPDDCOLORKEY key) { return m_pSurface->SetColorKey(flags, key); }
    HRESULT SetOverlayPosition(LONG, LONG) { return DDERR_UNSUPPORTED; }
    HRESULT SetPalette(IDirectDrawPalette *palette) { return m_pSurface->SetPalette(palette); }
    HRESULT Unlock(LPRECT) { return m_pSurface->Unlock(NULL); }
    HRESULT UpdateOverlay(LPRECT, IDirectDrawSurface7 *, LPRECT, DWORD, void *) { return DDERR_UNSUPPORTED; }
    HRESULT UpdateOverlayDisplay(DWORD) { return DDERR_UNSUPPORTED; }
    HRESULT UpdateOverlayZOrder(DWORD, IDirectDrawSurface7 *) { return DDERR_UNSUPPORTED; }
    HRESULT GetDDInterface(LPVOID *) { return DDERR_UNSUPPORTED; }
    HRESULT PageLock(DWORD) { return DD_OK; }
    HRESULT PageUnlock(DWORD) { return DD_OK; }
    HRESULT SetSurfaceDesc(LPDDSURFACEDESC2, DWORD) { LOG_ONCE("SetSurfaceDesc not supported"); return DDERR_UNSUPPORTED; }
    HRESULT SetPrivateData(REFIID, LPVOID, DWORD, DWORD) { return DDERR_UNSUPPORTED; }
    HRESULT GetPrivateData(REFIID, LPVOID, LPDWORD) { return DDERR_NOTFOUND; }
    HRESULT FreePrivateData(REFIID) { return DDERR_NOTFOUND; }
    HRESULT GetUniquenessValue(LPDWORD value) { *value = 0; return DD_OK; }
    HRESULT ChangeUniquenessValue() { return DD_OK; }
    HRESULT SetPriority(DWORD) { return DD_OK; }
    HRESULT GetPriority(LPDWORD priority) { *priority = 0; return DD_OK; }
    HRESULT SetLOD(DWORD) { return DD_OK; }
    HRESULT GetLOD(LPDWORD lod) { *lod = 0; return DD_OK; }

    Surface *m_pSurface;
};

IDirectDrawSurface7 *Surface::Interface7()
{
    if (m_p7 == NULL)
        m_p7 = new Surface7(this);
    AddRef();
    return m_p7;
}

Surface::~Surface()
{
    Destroy();
    delete m_p7;
}

class DirectDraw7 : public IDirectDraw7
{
public:
    explicit DirectDraw7(DirectDraw *directDraw) : m_pDD(directDraw) {}
    virtual ~DirectDraw7() {}

    HRESULT QueryInterface(REFIID iid, void **object) { return m_pDD->QueryInterface(iid, object); }
    ULONG AddRef() { return m_pDD->AddRef(); }
    ULONG Release() { return m_pDD->Release(); }

    HRESULT Compact() { return DD_OK; }
    HRESULT CreateClipper(DWORD flags, IDirectDrawClipper **clipper, IUnknown *outer)
    {
        return m_pDD->CreateClipper(flags, clipper, outer);
    }
    HRESULT CreatePalette(DWORD flags, LPPALETTEENTRY entries, IDirectDrawPalette **palette, IUnknown *outer)
    {
        return m_pDD->CreatePalette(flags, entries, palette, outer);
    }
    HRESULT CreateSurface(LPDDSURFACEDESC2 desc2, IDirectDrawSurface7 **surface, IUnknown *outer)
    {
        DDSURFACEDESC desc;
        IDirectDrawSurface *created = NULL;
        HRESULT result;

        FromDesc2(desc2, desc);
        result = m_pDD->CreateSurface(&desc, &created, outer);
        *surface = NULL;
        if (result == DD_OK) {
            *surface = static_cast<Surface *>(created)->Interface7();
            created->Release();
        }
        return result;
    }
    HRESULT DuplicateSurface(IDirectDrawSurface7 *, IDirectDrawSurface7 **) { return DDERR_UNSUPPORTED; }
    // The modes the game offers (800x600, 1024x768, 1280x1024 in 16 bits);
    // the shell shows each of them on the Mac's screen, scaled if needed.
    HRESULT EnumDisplayModes(DWORD, LPDDSURFACEDESC2, LPVOID context, LPDDENUMMODESCALLBACK2 callback)
    {
        static const DWORD kModes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 1024}};
        unsigned int index;

        for (index = 0; index < sizeof(kModes) / sizeof(kModes[0]) && callback; ++index) {
            DDSURFACEDESC desc;
            DDSURFACEDESC2 desc2;

            m_pDD->GetDisplayMode(&desc);
            desc.dwWidth = kModes[index][0];
            desc.dwHeight = kModes[index][1];
            desc.lPitch = (LONG)desc.dwWidth * 2;
            desc.dwFlags |= DDSD_REFRESHRATE;
            desc.dwRefreshRate = 60;
            ToDesc2(desc, &desc2);
            if (callback(&desc2, context) == 0)  // DDENUMRET_CANCEL
                break;
        }
        return DD_OK;
    }
    HRESULT EnumSurfaces(DWORD, LPDDSURFACEDESC2, LPVOID, void *) { return DDERR_UNSUPPORTED; }
    HRESULT FlipToGDISurface() { return DD_OK; }
    HRESULT GetCaps(LPDDCAPS driverCaps, LPDDCAPS emulatedCaps) { return m_pDD->GetCaps(driverCaps, emulatedCaps); }
    HRESULT GetDisplayMode(LPDDSURFACEDESC2 desc2)
    {
        DDSURFACEDESC desc;
        HRESULT result = m_pDD->GetDisplayMode(&desc);

        ToDesc2(desc, desc2);
        return result;
    }
    HRESULT GetFourCCCodes(LPDWORD count, LPDWORD codes) { return m_pDD->GetFourCCCodes(count, codes); }
    HRESULT GetGDISurface(IDirectDrawSurface7 **surface) { *surface = NULL; return DDERR_UNSUPPORTED; }
    HRESULT GetMonitorFrequency(LPDWORD frequency) { return m_pDD->GetMonitorFrequency(frequency); }
    HRESULT GetScanLine(LPDWORD line) { return m_pDD->GetScanLine(line); }
    HRESULT GetVerticalBlankStatus(BOOL *inBlank) { return m_pDD->GetVerticalBlankStatus(inBlank); }
    HRESULT Initialize(GUID *) { return DD_OK; }
    HRESULT RestoreDisplayMode() { return DD_OK; }
    HRESULT SetCooperativeLevel(HWND window, DWORD flags) { return m_pDD->SetCooperativeLevel(window, flags); }
    HRESULT SetDisplayMode(DWORD width, DWORD height, DWORD bpp, DWORD refresh, DWORD flags)
    {
        return m_pDD->SetDisplayMode(width, height, bpp, refresh, flags);
    }
    HRESULT WaitForVerticalBlank(DWORD flags, HANDLE event) { return m_pDD->WaitForVerticalBlank(flags, event); }
    HRESULT GetAvailableVidMem(LPDDSCAPS2 caps, LPDWORD total, LPDWORD free)
    {
        DDSCAPS plain;

        plain.dwCaps = caps ? caps->dwCaps : 0;
        return m_pDD->GetAvailableVidMem(&plain, total, free);
    }
    HRESULT GetSurfaceFromDC(HDC, IDirectDrawSurface7 **surface) { *surface = NULL; return DDERR_NOTFOUND; }
    HRESULT RestoreAllSurfaces() { return DD_OK; }
    HRESULT TestCooperativeLevel() { return DD_OK; }
    HRESULT GetDeviceIdentifier(LPDDDEVICEIDENTIFIER2 identifier, DWORD)
    {
        memset(identifier, 0, sizeof(*identifier));
        strcpy(identifier->szDriver, "ThiefPPC");
        strcpy(identifier->szDescription, "Mac OS DirectDraw (software)");
        return DD_OK;
    }
    HRESULT StartModeTest(LPSIZE, DWORD, DWORD) { return DDERR_UNSUPPORTED; }
    HRESULT EvaluateMode(DWORD, DWORD *) { return DDERR_UNSUPPORTED; }

    DirectDraw *m_pDD;
};

IDirectDraw7 *DirectDraw::Interface7()
{
    if (m_p7 == NULL)
        m_p7 = new DirectDraw7(this);
    AddRef();
    return m_p7;
}

DirectDraw::~DirectDraw()
{
    delete m_p7;
}

extern "C" HRESULT WINAPI DirectDrawCreate(GUID *guid, IDirectDraw **directDraw, void *outer)
{
    (void)guid;
    (void)outer;
    *directDraw = new DirectDraw;
    return DD_OK;
}

extern "C" void ThiefDDrawMarkStreamSample(void *surface)
{
    static_cast<Surface *>(static_cast<IDirectDrawSurface *>(surface))->m_bStreamSample = true;
}

extern "C" void ThiefDDrawInvalidate(void)
{
    s_bAllDirty = true;
}

// An 8-bit primary's area in its 16-bit shadow, through the palette.
static void ConvertRect(Surface *primary, const RECT &r)
{
    LONG left = r.left < 0 ? 0 : r.left, top = r.top < 0 ? 0 : r.top;
    LONG right = r.right > (LONG)primary->m_nWidth ? (LONG)primary->m_nWidth : r.right;
    LONG bottom = r.bottom > (LONG)primary->m_nHeight ? (LONG)primary->m_nHeight : r.bottom;

    for (LONG y = top; y < bottom; y++) {
        const unsigned char *from = primary->Row8(y) + left;
        unsigned short *to = (unsigned short *)(primary->m_pShadow + (DWORD)y * primary->m_nShadowPitch) + left;

        for (LONG x = left; x < right; x++)
            *to++ = s_aPaletteColours[*from++];
    }
}

static void ConvertPrimary(Surface *primary)
{
    ThiefProfScope zone(THIEF_PROF_BLIT);

    if (s_bPaletteChanged) {
        PALETTEENTRY entries[256];

        memset(entries, 0, sizeof(entries));
        if (s_pShownPalette != NULL)
            s_pShownPalette->GetEntries(0, 0, 256, entries);
        for (int i = 0; i < 256; i++) {
            unsigned r = entries[i].peRed, g = entries[i].peGreen, b = entries[i].peBlue;

            s_aPaletteColours[i] = s_bRGB555 ? (unsigned short)(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3))
                                             : (unsigned short)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
        }
        s_bPaletteChanged = false;
    }
    if (s_bAllDirty) {
        RECT all = {0, 0, (LONG)primary->m_nWidth, (LONG)primary->m_nHeight};

        ConvertRect(primary, all);
    } else {
        for (unsigned i = 0; i < s_nDirty; i++)
            ConvertRect(primary, s_aDirty[i]);
    }
}

extern "C" void ThiefDDrawPresent(void)
{
    if (s_pPrimary == NULL || (!s_bAllDirty && s_nDirty == 0))
        return;
    if (s_pPrimary->m_nBpp == 8) {
        if (s_pPrimary->m_pShadow == NULL)
            return;
        ConvertPrimary(s_pPrimary);
        if (gpThiefDDPresent)
            gpThiefDDPresent((const unsigned short *)s_pPrimary->m_pShadow, s_pPrimary->m_nShadowPitch,
                            s_pPrimary->m_nWidth, s_pPrimary->m_nHeight, s_bAllDirty ? NULL : s_aDirty,
                            s_bAllDirty ? 0 : s_nDirty);
    } else if (gpThiefDDPresent)
        gpThiefDDPresent((const unsigned short *)s_pPrimary->m_pPixels, s_pPrimary->m_nPitch, s_pPrimary->m_nWidth,
                        s_pPrimary->m_nHeight, s_bAllDirty ? NULL : s_aDirty, s_bAllDirty ? 0 : s_nDirty);
    s_nDirty = 0;
    s_bAllDirty = false;
}

// The picture in the screen format (the 8-bit primary's shadow, else the
// 16-bit primary) for the movie player, which writes its frames there and
// presents them itself; ThiefDDrawInvalidate brings the game's picture
// back afterwards.
extern "C" unsigned short *ThiefDDrawScreenBuffer(unsigned int *width, unsigned int *height, unsigned int *pitch)
{
    if (s_pPrimary == NULL)
        return NULL;
    *width = s_pPrimary->m_nWidth;
    *height = s_pPrimary->m_nHeight;
    if (s_pPrimary->m_nBpp == 8) {
        *pitch = s_pPrimary->m_nShadowPitch;
        return (unsigned short *)s_pPrimary->m_pShadow;
    }
    *pitch = s_pPrimary->m_nPitch;
    return (unsigned short *)s_pPrimary->m_pPixels;
}

extern "C" void ThiefDDrawPresentScreenArea(const RECT *area)
{
    unsigned int width, height, pitch;
    unsigned short *pixels = ThiefDDrawScreenBuffer(&width, &height, &pitch);

    if (pixels != NULL && gpThiefDDPresent)
        gpThiefDDPresent(pixels, pitch, width, height, area, 1);
}

extern "C" const unsigned short *ThiefDDrawPrimary(unsigned int *width, unsigned int *height, unsigned int *pitch)
{
    if (s_pPrimary == NULL)
        return NULL;
    *width = s_pPrimary->m_nWidth;
    *height = s_pPrimary->m_nHeight;
    if (s_pPrimary->m_nBpp == 8) {
        // The picture as last presented (the pointer and screenshots).
        *pitch = s_pPrimary->m_nShadowPitch;
        return (const unsigned short *)s_pPrimary->m_pShadow;
    }
    *pitch = s_pPrimary->m_nPitch;
    return (const unsigned short *)s_pPrimary->m_pPixels;
}
