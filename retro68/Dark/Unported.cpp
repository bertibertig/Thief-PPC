// Thief PPC: stand-ins for what is not reconstructed yet.
//
// WinMain (x:\prj\tech\winsrc\entrywin\entrywin.cpp, Dromed.exe 0x00652A60)
// calls _AppMain (appcore), which builds the application aggregate and
// every engine system (CoreEngineCreateObjects, init.cpp 0x0041C5A0:
// application, display device, game shell, resource and loop managers,
// ...), then runs the loop. Until those are reconstructed, this WinMain
// reads the config (CoreEngineCreateObjects' config part), sets the 8-bit
// 640x480 screen up and walks the mission loop's first states
// (drkmislp.cpp cMissionLoopClient::OnFrame): the intro movie unless
// skip_intro, the main menu, mission 1's flags from MISSFLAG.STR and its
// briefing movie B01 (movie.cpp through the platform movie player). The
// main menu is still the m1.2 picture: MAIN.PCX from res\intrface.crf
// (namedres storezip/zipstrm/pcx) blitted to the palettized primary, the
// palette dimmed once, and Garrett's line at a locked door
// (Garrett\German\GAR003.WAV from res\snd.crf, sndsrc's IMA ADPCM
// decoder, DirectSound); a click stands for New Game, Escape quits.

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
#include "movie.h"
#include "pcx.h"
#include "storezip.h"

#define BOOT_WIDTH 640
#define BOOT_HEIGHT 480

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

static IDirectDrawSurface *s_pPrimary;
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
    IDirectDrawSurface *primary = s_pPrimary, *offscreen = NULL;
    cZipStorage *zip;
    IStoreStream *stream;
    grs_bitmap *bm;
    uchar *palette;
    int i, y;

    if (primary == NULL)
        return;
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
    if (s_pPalette == NULL) {
        directDraw->CreatePalette(DDPCAPS_8BIT | DDPCAPS_ALLOW256, s_aColours, &s_pPalette, NULL);
        primary->SetPalette(s_pPalette);
    } else {
        s_pPalette->SetEntries(0, 0, 256, s_aColours);
    }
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

// panltool.cpp MoviePanel (0x004BE9F0) pushes a movie loop mode whose
// client (cMovieClient::ReceiveMessage) calls MoviePlaySynchronous; the
// loop modes are not reconstructed, so the movie plays at once. The SFX
// shutdown around it is left out (no SFX system yet).
static int MoviePanel(const char *name)
{
    char path[256];

    if (config_get_raw("no_movies", NULL, 0))
        return 0;
    if (!find_file_in_config_path(path, name, "movie_path")) {
        ThiefLogAlways("boot: %s not in movie_path", name);
        return 0;
    }
    MoviePlaySynchronous(path);
    return 1;
}

// drkmislp.cpp PushMovieOrBookMode (0x00591D10): "<name>.avi", or the
// book mode with "<name>_text_bg" when there is no movie (not
// reconstructed: logged).
static void PushMovieOrBookMode(const char *name)
{
    char movie[16];

    sprintf(movie, "%s.avi", name);
    if (!MoviePanel(movie))
        ThiefLogAlways("boot: no movie %s; the book mode is not reconstructed", movie);
}

// cMissionLoopClient::LoadFlags (0x00591990): the "flags" field of
// "miss_<n>" in the string resource missflag (strings.crf MISSFLAG.STR),
// parsed by the struct desc tools as flag names. The string resource
// and struct desc systems are not reconstructed: the line is read here.
static ulong LoadFlags(int mission)
{
    static const char *const names[] = { "skip", "no_briefing", "no_loadout", "cutscene", "end" };
    cZipStorage *zip = OpenArchive("strings.crf");
    IStoreStream *stream = zip ? zip->OpenStream("MISSFLAG.STR", 0) : NULL;
    char key[16], *text, *line, *value;
    ulong flags = 0;
    long size;
    unsigned i;

    if (stream == NULL) {
        ThiefLogAlways("boot: MISSFLAG.STR not in strings.crf");
        if (zip)
            zip->Release();
        return 0;
    }
    size = stream->GetSize();
    text = (char *)f_malloc((size_t)size + 1);
    stream->Read(size, text);
    text[size] = 0;
    stream->Close();
    stream->Release();
    zip->Release();
    sprintf(key, "miss_%d:", mission);
    for (line = strtok(text, "\r\n"); line != NULL; line = strtok(NULL, "\r\n")) {
        if (strncmp(line, key, strlen(key)) != 0 || (value = strchr(line, '"')) == NULL)
            continue;
        for (value = strtok(value + 1, "\", \t\""); value != NULL; value = strtok(NULL, "\", \t\""))
            for (i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
                if (strcmp(value, names[i]) == 0)
                    flags |= 1UL << i;
        break;
    }
    f_free(text);
    ThiefLogAlways("boot: miss_%d flags 0x%lx", mission, flags);
    return flags;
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

// The main menu (drkmenu.cpp cMainMenu, SwitchToMainMenuMode) is not
// reconstructed: MAIN.PCX is shown as in m1.2 (speech, palette dimmed
// after 6 s and restored after 9 s) and a click stands for "Neues Spiel"
// and "Training anfangen". 1: start the game, 0: quit (Escape).
static int MainMenu(IDirectDraw *directDraw, IDirectSound *directSound)
{
    IDirectSoundBuffer *speech = NULL;
    DWORD start, lastShown = 0;
    MSG message;
    int result = -1, positionLogged = 0, dimmed = 0;

    ShowPicture(directDraw);
    if (directSound != NULL)
        speech = PlaySpeech(directSound);
    start = GetTickCount();
    while (result < 0) {
        while (result < 0 && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT || (message.message == WM_KEYDOWN && message.wParam == VK_ESCAPE))
                result = 0;
            else if (message.message == WM_LBUTTONDOWN)
                result = 1;
            else {
                TranslateMessage(&message);
                DispatchMessageA(&message);
            }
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
    ThiefLogAlways("boot: main menu %s after %lu ms", result ? "new game" : "quit",
                   (unsigned long)(GetTickCount() - start));
    if (speech != NULL)
        speech->Release();
    if (dimmed == 1)
        SetBrightness(100);
    return result;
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
    DWORD start;
    ulong flags;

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
    {
        DDSURFACEDESC desc;

        // The game's screen (the display device's primary) exists before
        // the mission loop's first state plays the intro into it.
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DDSD_CAPS;
        desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
        if (directDraw->CreateSurface(&desc, &s_pPrimary, NULL) != DD_OK)
            ThiefLogAlways("boot: no primary surface");
    }
    if (DirectSoundCreate(NULL, &directSound, NULL) == DS_OK)
        directSound->SetCooperativeLevel(window, DSSCL_PRIORITY);

    // cMissionLoopClient::OnFrame (drkmislp.cpp 0x00591440) state 1: the
    // intro unless skip_intro, which it then sets unless always_play_intro
    // (cam.cfg keeps it, so the intro plays once).
    if (!config_get_raw("skip_intro", NULL, 0)) {
        PushMovieOrBookMode("intro");
        if (!config_get_raw("always_play_intro", NULL, 0))
            config_set_string("skip_intro", "");
    }
    // State 2: the main menu; New Game resets the mission loop to
    // mission 1 (states 3 and 4: sim reset, no select_missions).
    if (MainMenu(directDraw, directSound)) {
        // State 5: the mission's flags (miss_1: no_loadout); state 6: the
        // briefing B01 unless no_briefing.
        flags = LoadFlags(1);
        if (!(flags & 2))
            PushMovieOrBookMode("B01");
        // State 7: the loading mode, then miss1.mis (Phase 3).
        ThiefLogAlways("boot: loading miss1.mis is Phase 3 (not reconstructed)");
    }
    ThiefLogAlways("boot: done");
    if (directSound != NULL)
        directSound->Release();
    if (s_pPalette != NULL)
        s_pPalette->Release();
    if (s_pPrimary != NULL)
        s_pPrimary->Release();
    directDraw->Release();
    return 0;
}
