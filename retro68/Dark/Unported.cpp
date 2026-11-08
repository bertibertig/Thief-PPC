// Thief PPC: stand-ins for what is not reconstructed yet.
//
// WinMain (x:\prj\tech\winsrc\entrywin\entrywin.cpp, Dromed.exe 0x00652A60)
// calls _AppMain (appcore), which builds the application aggregate and
// every engine system (CoreEngineCreateObjects, init.cpp 0x0041C5A0:
// application, display device, game shell, resource and loop managers,
// ...), then runs the loop. Until those are reconstructed, this WinMain
// does the m1.1 part with the reconstructed resource code: it opens
// res\intrface.crf as a zip storage (namedres storezip/zipstrm), loads the
// main menu picture MAIN.PCX with its palette (namedres pcx), shows it in
// an 8-bit display mode as the game does (an offscreen surface blitted to
// the palettized primary; m1.2 dims and restores the palette once) and
// plays Garrett's line at a locked door (Garrett\German\GAR003.WAV: "Die
// ist abgeschlossen. Vielleicht bekomme ich sie mit dem Dietrich auf.
// Bestimmt aber mit dem passenden Schluessel."; m1.1 and m1.2 played
// garstrn1.wav, a strain noise, not speech) from res\snd.crf, decoded by sndsrc's IMA ADPCM decoder, through
// DirectSound. Escape, a click or the autotest's quit end it.

#include <stdio.h>
#include <string.h>

#include "ddraw.h"
#include "dsound.h"
#include "win32.h"

#include "cfgtool.h"
#include "config.h"
#include "drkinit.h"
#include "filestrm.h"
#include "imaadpcm.h"
#include "init.h"
#include "pcx.h"
#include "storezip.h"

#define BOOT_WIDTH 640
#define BOOT_HEIGHT 480
#define BOOT_SECONDS 20

// The resource system's allocator (IResMemOverride of the resource
// manager): plain f_malloc / f_free.
class cBootMem : public IResMemOverride {
public:
    long QueryInterface(const void *, void **object) { *object = this; return 0; }
    ulong AddRef() { return 1; }
    ulong Release() { return 1; }
    void *Alloc(ulong size) { return f_malloc(size); }
    void Free(void *block) { f_free(block); }
};

static cBootMem s_BootMem;

// drkinit.c 0x005923A0 (CreateDark: CreateDarkStuff, the damage model,
// inventory, AI services) is not reconstructed yet.
extern "C" void CreateDark(void)
{
    ThiefLogAlways("boot: CreateDark (not reconstructed)");
}

// A .crf archive (found through the config's resname_base, ".\patches+.\res"
// in install.cfg) as a storage, NULL when it cannot be opened.
static cZipStorage *OpenArchive(const char *name)
{
    cFileStream *file = new cFileStream(NULL);
    cZipStorage *zip;
    DWORD start = GetTickCount();
    char path[256];

    if (!find_file_in_config_path(path, name, "resname_base")) {
        ThiefLogAlways("boot: %s not in resname_base", name);
        file->Release();
        return NULL;
    }

    file->SetName(path);
    if (!file->Open()) {
        ThiefLogAlways("boot: cannot open %s", path);
        file->Release();
        return NULL;
    }
    zip = new cZipStorage(NULL, file, path);
    file->Release();
    ThiefLogAlways("boot: %s directory read in %lu ms", path, (unsigned long)(GetTickCount() - start));
    return zip;
}

static IDirectDrawPalette *s_pPalette;
static PALETTEENTRY s_aColours[256];

// The palette at brightness percent of MAIN.PCX's (m1.2: SetEntries on
// the primary's palette while it is shown).
static void SetBrightness(int percent)
{
    PALETTEENTRY entries[256];
    int i;

    if (s_pPalette == NULL)
        return;
    for (i = 0; i < 256; ++i) {
        entries[i].peRed = (BYTE)(s_aColours[i].peRed * percent / 100);
        entries[i].peGreen = (BYTE)(s_aColours[i].peGreen * percent / 100);
        entries[i].peBlue = (BYTE)(s_aColours[i].peBlue * percent / 100);
        entries[i].peFlags = 0;
    }
    s_pPalette->SetEntries(0, 0, 256, entries);
}

static void ShowPicture(IDirectDraw *directDraw)
{
    DDSURFACEDESC desc;
    IDirectDrawSurface *primary = NULL, *offscreen = NULL;
    cZipStorage *zip;
    IStoreStream *stream;
    grs_bitmap *bm;
    uchar *palette;
    int i, y;

    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    if (directDraw->CreateSurface(&desc, &primary, NULL) != DD_OK) {
        ThiefLogAlways("boot: no primary surface");
        return;
    }
    zip = OpenArchive("intrface.crf");
    if (zip == NULL)
        return;
    stream = zip->OpenStream("MAIN.PCX", 0);
    if (stream == NULL) {
        ThiefLogAlways("boot: MAIN.PCX not in intrface.crf");
        zip->Release();
        return;
    }
    bm = ResPcxReadImage(stream, &s_BootMem);
    palette = (uchar *)ResPcxReadPalette(stream, &s_BootMem);
    stream->Close();
    stream->Release();
    zip->Release();
    if (bm == NULL || palette == NULL) {
        ThiefLogAlways("boot: MAIN.PCX unreadable (image %p palette %p)", (void *)bm, (void *)palette);
        return;
    }
    ThiefLogAlways("boot: MAIN.PCX %dx%d type %d row %d", bm->w, bm->h, bm->type, bm->row);
    for (i = 0; i < 256; ++i) {
        s_aColours[i].peRed = palette[i * 3];
        s_aColours[i].peGreen = palette[i * 3 + 1];
        s_aColours[i].peBlue = palette[i * 3 + 2];
        s_aColours[i].peFlags = 0;
    }
    directDraw->CreatePalette(DDPCAPS_8BIT | DDPCAPS_ALLOW256, s_aColours, &s_pPalette, NULL);
    primary->SetPalette(s_pPalette);
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    desc.dwWidth = bm->w;
    desc.dwHeight = bm->h;
    if (directDraw->CreateSurface(&desc, &offscreen, NULL) == DD_OK) {
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        if (offscreen->Lock(NULL, &desc, 0, NULL) == DD_OK) {
            for (y = 0; y < bm->h; ++y)
                memcpy((uchar *)desc.lpSurface + y * desc.lPitch, bm->bits + y * bm->row, bm->w);
            offscreen->Unlock(NULL);
        }
        if (primary->BltFast(0, 0, offscreen, NULL, DDBLTFAST_WAIT) != DD_OK)
            ThiefLogAlways("boot: BltFast to the primary failed");
        offscreen->Release();
    }
    s_BootMem.Free(palette);
    s_BootMem.Free(bm);
}

static ushort LE16(const uchar *bytes)
{
    return (ushort)(bytes[0] | (bytes[1] << 8));
}

static ulong LE32(const uchar *bytes)
{
    return (ulong)bytes[0] | ((ulong)bytes[1] << 8) | ((ulong)bytes[2] << 16) | ((ulong)bytes[3] << 24);
}

static IDirectSoundBuffer *PlaySpeech(IDirectSound *directSound)
{
    cZipStorage *zip;
    IStore *folder;
    IStoreStream *stream;
    uchar *wave, *data = NULL, *format = NULL;
    long size, offset, dataBytes = 0;
    ulong samples, block, blockAlign, perBlock, decoded = 0, state;
    short *pcm;
    WAVEFORMATEX pcmFormat;
    DSBUFFERDESC desc;
    IDirectSoundBuffer *buffer = NULL;
    void *audio1, *audio2;
    DWORD bytes1, bytes2;

    zip = OpenArchive("snd.crf");
    if (zip == NULL)
        return NULL;
    folder = zip->GetSubstorage("Garrett\\German", 0);
    stream = folder ? folder->OpenStream("GAR003.WAV", 0) : NULL;
    if (stream == NULL) {
        ThiefLogAlways("boot: Garrett\\German\\GAR003.WAV not in snd.crf");
        if (folder)
            folder->Release();
        zip->Release();
        return NULL;
    }
    size = stream->GetSize();
    wave = (uchar *)f_malloc((size_t)size);
    stream->Read(size, (char *)wave);
    stream->Close();
    stream->Release();
    folder->Release();
    zip->Release();
    for (offset = 12; offset + 8 <= size; offset += 8 + ((LE32(wave + offset + 4) + 1) & ~1UL)) {
        if (memcmp(wave + offset, "fmt ", 4) == 0)
            format = wave + offset + 8;
        else if (memcmp(wave + offset, "data", 4) == 0) {
            data = wave + offset + 8;
            dataBytes = (long)LE32(wave + offset + 4);
        }
    }
    if (format == NULL || data == NULL || LE16(format) != 0x11 || LE16(format + 2) != 1) {
        ThiefLogAlways("boot: GAR003.WAV is not mono IMA ADPCM");
        f_free(wave);
        return NULL;
    }
    blockAlign = LE16(format + 12);
    perBlock = LE16(format + 18);
    samples = (ulong)(dataBytes / (long)blockAlign) * perBlock;
    if (dataBytes % (long)blockAlign > 4)
        samples += (ulong)(dataBytes % (long)blockAlign - 4) * 2 + 1;
    pcm = (short *)f_malloc(samples * 2);
    for (block = 0; decoded < samples; ++block) {
        ulong count = samples - decoded < perBlock ? samples - decoded : perBlock;

        DecompressIMABlockPartial((short *)(data + block * blockAlign), pcm + decoded, (int)count, 1, &state);
        decoded += count;
    }
    ThiefLogAlways("boot: GAR003.WAV %lu Hz, %lu samples in %lu blocks of %lu", LE32(format + 4), samples, block,
                   blockAlign);
    memset(&pcmFormat, 0, sizeof(pcmFormat));
    pcmFormat.wFormatTag = WAVE_FORMAT_PCM;
    pcmFormat.nChannels = 1;
    pcmFormat.nSamplesPerSec = LE32(format + 4);
    pcmFormat.wBitsPerSample = 16;
    pcmFormat.nBlockAlign = 2;
    pcmFormat.nAvgBytesPerSec = pcmFormat.nSamplesPerSec * 2;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_STATIC | DSBCAPS_CTRLVOLUME;
    desc.dwBufferBytes = samples * 2;
    desc.lpwfxFormat = &pcmFormat;
    if (directSound->CreateSoundBuffer(&desc, &buffer, NULL) == DS_OK &&
        buffer->Lock(0, samples * 2, &audio1, &bytes1, &audio2, &bytes2, 0) == DS_OK) {
        uchar *to = (uchar *)audio1;
        ulong i;

        // DirectSound takes the Windows byte order.
        for (i = 0; i < bytes1 / 2; ++i) {
            to[i * 2] = (uchar)pcm[i];
            to[i * 2 + 1] = (uchar)((ushort)pcm[i] >> 8);
        }
        buffer->Unlock(audio1, bytes1, audio2, bytes2);
        buffer->Play(0, 0, 0);
    } else {
        ThiefLogAlways("boot: no sound buffer");
    }
    f_free(pcm);
    f_free(wave);
    return buffer;
}

static LRESULT CALLBACK BootWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE)
            PostMessageA(window, WM_CLOSE, 0, 0);
        return 0;
    case WM_LBUTTONDOWN:
        PostMessageA(window, WM_CLOSE, 0, 0);
        return 0;
    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wParam, lParam);
}

// The config variables the coming startup steps read, as the startup
// sees them after CoreEngineCreateObjects' config part.
static void LogConfig(void)
{
    static const char *const vars[] = {
        "game", "dark", "default_gamesys", "language", "resname_base", "load_path", "include_path",
        "movie_path", "script_module_path", "game_screen_size", "game_screen_depth",
        "game_hardware", "sfx_channels", "skip_starting_checks",
    };
    char value[80];
    unsigned i;

    for (i = 0; i < sizeof(vars) / sizeof(vars[0]); ++i) {
        if (config_get_raw(vars[i], value, sizeof(value)))
            ThiefLogAlways("boot: config %s = \"%s\"", vars[i], value);
        else
            ThiefLogAlways("boot: config %s undefined", vars[i]);
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR commandLine, int)
{
    static char empty[1];
    const char *argv[32];
    int argc = 1;
    WNDCLASSA windowClass;
    HWND window;
    IDirectDraw *directDraw = NULL;
    IDirectSound *directSound = NULL;
    IDirectSoundBuffer *speech = NULL;
    DWORD start, lastShown = 0;
    MSG message;
    int running = 1, positionLogged = 0, dimmed = 0;

    ThiefLogAlways("boot: Thief PPC m2 (stand-in WinMain)");
    // entrywin.cpp WinMain (0x00652A60): up to 30 space-separated
    // arguments after an empty program name, then _AppMain, which reaches
    // CoreEngineCreateObjects through AppCreateObjects.
    argv[0] = empty;
    for (argv[1] = strtok(commandLine, " "); argv[argc] != NULL && argc <= 30;)
        argv[++argc] = strtok(NULL, " ");
    start = GetTickCount();
    CoreEngineCreateObjects(argc, argv);
    ThiefLogAlways("boot: config read in %lu ms", (unsigned long)(GetTickCount() - start));
    LogConfig();
    memset(&windowClass, 0, sizeof(windowClass));
    windowClass.lpfnWndProc = BootWindowProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = "Thief";
    RegisterClassA(&windowClass);
    window = CreateWindowExA(0, "Thief", "Thief", WS_POPUP, 0, 0, BOOT_WIDTH, BOOT_HEIGHT, NULL, NULL, instance, NULL);
    if (DirectDrawCreate(NULL, &directDraw, NULL) != DD_OK)
        return 1;
    directDraw->SetCooperativeLevel(window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
    directDraw->SetDisplayMode(BOOT_WIDTH, BOOT_HEIGHT, 8, 0, 0);
    ShowPicture(directDraw);
    if (DirectSoundCreate(NULL, &directSound, NULL) == DS_OK) {
        directSound->SetCooperativeLevel(window, DSSCL_PRIORITY);
        speech = PlaySpeech(directSound);
    }
    start = GetTickCount();
    while (running && GetTickCount() - start < BOOT_SECONDS * 1000) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                running = 0;
                break;
            }
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        // The game shows a frame per loop pass; the picture here does not
        // change, so it is shown again every 100 ms (the autotest's "shot"
        // takes the next picture shown).
        if (speech != NULL && !positionLogged && GetTickCount() - start >= 1500) {
            DWORD play = 0, write = 0, status = 0;

            speech->GetCurrentPosition(&play, &write);
            speech->GetStatus(&status);
            ThiefLogAlways("boot: speech at byte %lu after 1.5 s, status 0x%lx", (unsigned long)play,
                           (unsigned long)status);
            positionLogged = 1;
        }
        if (dimmed == 0 && GetTickCount() - start >= 6000) {
            SetBrightness(50);
            ThiefLogAlways("boot: palette at 50 %%");
            dimmed = 1;
        } else if (dimmed == 1 && GetTickCount() - start >= 9000) {
            SetBrightness(100);
            ThiefLogAlways("boot: palette at 100 %%");
            dimmed = 2;
        }
        if (GetTickCount() - lastShown >= 100) {
            ThiefDDrawInvalidate();
            lastShown = GetTickCount();
        }
        Sleep(10);
    }
    ThiefLogAlways("boot: done after %lu ms", (unsigned long)(GetTickCount() - start));
    if (speech != NULL)
        speech->Release();
    if (directSound != NULL)
        directSound->Release();
    directDraw->Release();
    return 0;
}
