// Thief PPC: stand-in for the front end's main menu and New Game screen
// (drkmenu.cpp cMainMenu/cNewGame on cDarkPanel, drkpanl.cpp), until the
// loop modes, the gadget/ui libraries, the font library and the 2D
// canvases are reconstructed. It draws from the original resources the
// way cDarkPanel lays a panel out: the panel picture (<name>.PCX), the
// button rectangles (<name>R.BIN, 16-bit left, top, right, bottom), the
// button strings (german\<name>.STR) and, for the main menu, the
// animations listed in MAINM.STR (frames <anim>_<n>.PCX, x,y, fps,
// r = back and forth, l = loop) with the German logo german\Main_1.pcx.
// Texts use the anti-aliased LG fonts (FONTAA36.FON, FONTAA20.FON: 8-bit
// font with 16 coverage levels, x offset table, one bitmap of all
// characters; strings are code page 437 like the fonts).
//
// The canvas is 16-bit as in the original (font_setup gives these fonts
// the flat16 translucent blitter, and thiefref's text colours are not in
// the panels' palettes): the 8-bit pictures go through their palette.
// The pointer is CURSOR.PCX drawn over the canvas.
// Not the original's: the text colours are taken from thiefref
// screenshots (normal, hovered, selected) instead of the panel style, the
// coverage levels are blended linearly instead of through the font
// library's translucency tables, and only the buttons on the way into a
// mission do something (New Game, Intro, Quit; difficulty, Start
// Training, Skip Training, Back).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ddraw.h"
#include "win32.h"

#include "pcx.h"
#include "storezip.h"
#include "UnportedMenu.h"

#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 480

// thiefref: normal, under the pointer, selected difficulty.
#define TEXT_NORMAL 0x399610UL
#define TEXT_HOVER 0x94FF52UL
#define TEXT_SELECTED 0xFFFF42UL

class cMenuMem : public IResMemOverride {
public:
    long QueryInterface(const void *, void **object) { *object = this; return 0; }
    ulong AddRef() { return 1; }
    ulong Release() { return 1; }
    void *Alloc(ulong size) { return f_malloc(size); }
    void Free(void *block) { f_free(block); }
};

static cMenuMem s_Mem;

struct sMenuFont {
    uchar *data;
    int first, last, rowBytes, height;
    const uchar *bits;
};

struct sMenuAnim {
    int x, y, frames, current, step, pingPong;
    DWORD period, next;
    grs_bitmap *frame[16];
};

struct sMenuText {
    int font;  // 0: FONTAA36, 1: FONTAA20
    char text[64];
    RECT rect;
};

static ushort s_aCanvas[SCREEN_WIDTH * SCREEN_HEIGHT];
static uchar s_aPanel[SCREEN_WIDTH * SCREEN_HEIGHT];
static uchar s_aPalette[768];
static ushort s_aPixel[256];  // the palette in the screen's format
static int s_bRGB555;
static sMenuFont s_aFont[2];
static const ulong s_aColour[3] = { TEXT_NORMAL, TEXT_HOVER, TEXT_SELECTED };

static IStoreStream *OpenResource(cZipStorage *zip, const char *folder, const char *name)
{
    IStore *store = folder ? zip->GetSubstorage(folder, 0) : NULL;
    IStoreStream *stream = store ? store->OpenStream(name, 0) : zip->OpenStream(name, 0);

    if (store)
        store->Release();
    return stream;
}

static uchar *ReadResource(cZipStorage *zip, const char *folder, const char *name, long *size)
{
    IStoreStream *stream = OpenResource(zip, folder, name);
    uchar *data;

    if (stream == NULL) {
        ThiefLogAlways("menu: %s%s%s not in intrface.crf", folder ? folder : "", folder ? "\\" : "", name);
        return NULL;
    }
    *size = stream->GetSize();
    data = (uchar *)f_malloc((size_t)*size + 1);
    stream->Read(*size, (char *)data);
    data[*size] = 0;
    stream->Close();
    stream->Release();
    return data;
}

static grs_bitmap *ReadPcx(cZipStorage *zip, const char *folder, const char *name, uchar *palette, int quiet = 0)
{
    IStoreStream *stream = OpenResource(zip, folder, name);
    grs_bitmap *bm;

    if (stream == NULL) {
        if (!quiet)
            ThiefLogAlways("menu: %s not in intrface.crf", name);
        return NULL;
    }
    bm = ResPcxReadImage(stream, &s_Mem);
    if (bm != NULL && palette != NULL) {
        uchar *colours = (uchar *)ResPcxReadPalette(stream, &s_Mem);

        if (colours != NULL) {
            memcpy(palette, colours, 768);
            s_Mem.Free(colours);
        }
    }
    stream->Close();
    stream->Release();
    return bm;
}

// The value of `key: "value"` in a string file.
static int FindString(const char *text, const char *key, char *value, int size)
{
    size_t length = strlen(key);
    const char *line = text, *from, *to;

    while (line != NULL && *line) {
        while (*line == ' ' || *line == '\t')
            ++line;
        if (strncmp(line, key, length) == 0 && line[length] == ':' && (from = strchr(line, '"')) != NULL &&
            (to = strchr(from + 1, '"')) != NULL && (to - from - 1) < size) {
            memcpy(value, from + 1, (size_t)(to - from - 1));
            value[to - from - 1] = 0;
            return 1;
        }
        line = strchr(line, '\n');
        if (line)
            ++line;
    }
    value[0] = 0;
    return 0;
}

static int ReadRects(cZipStorage *zip, const char *name, RECT *rects, int count)
{
    long size;
    uchar *data = ReadResource(zip, NULL, name, &size);
    int i;

    if (data == NULL)
        return 0;
    for (i = 0; i < count && (i + 1) * 8 <= size; ++i) {
        rects[i].left = (short)(data[i * 8] | data[i * 8 + 1] << 8);
        rects[i].top = (short)(data[i * 8 + 2] | data[i * 8 + 3] << 8);
        rects[i].right = (short)(data[i * 8 + 4] | data[i * 8 + 5] << 8);
        rects[i].bottom = (short)(data[i * 8 + 6] | data[i * 8 + 7] << 8);
    }
    f_free(data);
    return i;
}

// grs_font: type at 0, first and last character at 0x24/0x26, offset of
// the x table at 0x48 and of the bitmap at 0x4C, row bytes and height at
// 0x50/0x52 (font library font_setup 0x005EADF0).
static int LoadFont(cZipStorage *zip, const char *name, sMenuFont *font)
{
    long size;
    uchar *data = ReadResource(zip, NULL, name, &size);

    if (data == NULL || size < 0x54 || (data[0] | data[1] << 8) != 1) {
        ThiefLogAlways("menu: %s is not an 8-bit font", name);
        f_free(data);
        return 0;
    }
    font->data = data;
    font->first = (short)(data[0x24] | data[0x25] << 8);
    font->last = (short)(data[0x26] | data[0x27] << 8);
    font->rowBytes = (short)(data[0x50] | data[0x51] << 8);
    font->height = (short)(data[0x52] | data[0x53] << 8);
    font->bits = data + (data[0x4C] | data[0x4D] << 8 | data[0x4E] << 16 | (ulong)data[0x4F] << 24);
    return 1;
}

static int CharOffset(const sMenuFont *font, int index)
{
    const uchar *table = font->data + 0x54 + index * 2;

    return (short)(table[0] | table[1] << 8);
}

static int TextWidth(const sMenuFont *font, const char *text)
{
    int width = 0, c;

    for (; *text; ++text) {
        c = (uchar)*text;
        if (c >= font->first && c <= font->last)
            width += CharOffset(font, c - font->first + 1) - CharOffset(font, c - font->first);
    }
    return width;
}

static ushort Pack(int r, int g, int b)
{
    if (s_bRGB555)
        return (ushort)((r >> 3) << 10 | (g >> 3) << 5 | b >> 3);
    return (ushort)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
}

// Coverage level (1..15) of the text colour over the pixel.
static ushort Blend(int colour, int level, ushort background)
{
    int alpha = level >= 15 ? 15 : level, r, g, b;

    if (s_bRGB555) {
        r = background >> 10 & 31;
        g = background >> 5 & 31;
        b = background & 31;
        r = r << 3 | r >> 2;
        g = g << 3 | g >> 2;
    } else {
        r = background >> 11 & 31;
        g = background >> 5 & 63;
        b = background & 31;
        r = r << 3 | r >> 2;
        g = g << 2 | g >> 4;
    }
    b = b << 3 | b >> 2;
    r = ((int)(s_aColour[colour] >> 16 & 0xFF) * alpha + r * (15 - alpha)) / 15;
    g = ((int)(s_aColour[colour] >> 8 & 0xFF) * alpha + g * (15 - alpha)) / 15;
    b = ((int)(s_aColour[colour] & 0xFF) * alpha + b * (15 - alpha)) / 15;
    return Pack(r, g, b);
}

// The text centred in its rectangle.
static void DrawText(const sMenuText *item, int colour)
{
    const sMenuFont *font = &s_aFont[item->font];
    int x, y, row, column, c, from, to;
    const char *text;

    if (font->data == NULL || item->text[0] == 0)
        return;
    x = (int)(item->rect.left + item->rect.right - TextWidth(font, item->text)) / 2;
    y = (int)(item->rect.top + item->rect.bottom - font->height) / 2;
    for (text = item->text; *text; ++text) {
        c = (uchar)*text;
        if (c < font->first || c > font->last)
            continue;
        from = CharOffset(font, c - font->first);
        to = CharOffset(font, c - font->first + 1);
        for (row = 0; row < font->height; ++row) {
            const uchar *source = font->bits + row * font->rowBytes + from;
            int sy = y + row;

            if (sy < 0 || sy >= SCREEN_HEIGHT)
                continue;
            for (column = 0; column < to - from; ++column) {
                int sx = x + column;

                if (source[column] != 0 && sx >= 0 && sx < SCREEN_WIDTH)
                    s_aCanvas[sy * SCREEN_WIDTH + sx] = Blend(colour, source[column], s_aCanvas[sy * SCREEN_WIDTH + sx]);
            }
        }
        x += to - from;
    }
}

static void CopyBitmap(uchar *to, const grs_bitmap *bm, int x, int y)
{
    int row, width = bm->w;

    if (x < 0 || y < 0 || x + width > SCREEN_WIDTH)
        return;
    for (row = 0; row < bm->h && y + row < SCREEN_HEIGHT; ++row)
        memcpy(to + (y + row) * SCREEN_WIDTH + x, bm->bits + row * bm->row, (size_t)width);
}

// An 8-bit picture into the 16-bit canvas through the panel's palette.
static void ConvertBitmap(const uchar *from, int fromRow, int width, int height, int x, int y)
{
    int row, column;

    if (x < 0 || y < 0 || x + width > SCREEN_WIDTH)
        return;
    for (row = 0; row < height && y + row < SCREEN_HEIGHT; ++row) {
        const uchar *source = from + row * fromRow;
        ushort *to = s_aCanvas + (y + row) * SCREEN_WIDTH + x;

        for (column = 0; column < width; ++column)
            to[column] = s_aPixel[source[column]];
    }
}

// The mouse pointer: CURSOR.PCX with its own palette
// (cDarkPanel::CursorPalette 0x0059C500), index 0 transparent, the tip at
// its top left corner; drawn over the canvas, never into it.
static grs_bitmap *s_pCursor;
static ushort s_aCursorPixel[256];
static int s_nMouseX = SCREEN_WIDTH / 2, s_nMouseY = SCREEN_HEIGHT / 2;

static void CursorRect(RECT *rect)
{
    rect->left = s_nMouseX;
    rect->top = s_nMouseY;
    rect->right = s_pCursor ? s_nMouseX + s_pCursor->w : s_nMouseX;
    rect->bottom = s_pCursor ? s_nMouseY + s_pCursor->h : s_nMouseY;
    if (rect->right > SCREEN_WIDTH)
        rect->right = SCREEN_WIDTH;
    if (rect->bottom > SCREEN_HEIGHT)
        rect->bottom = SCREEN_HEIGHT;
}

// An area of the canvas (NULL: all of it) with the pointer into the
// primary through a 16-bit offscreen surface.
static void Show(IDirectDraw *directDraw, IDirectDrawSurface *primary, const RECT *part)
{
    static IDirectDrawSurface *offscreen;
    DDSURFACEDESC desc;
    RECT area = { 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT }, pointer;
    int x, y;

    if (part != NULL) {
        area = *part;
        if (area.left < 0)
            area.left = 0;
        if (area.top < 0)
            area.top = 0;
        if (area.right > SCREEN_WIDTH)
            area.right = SCREEN_WIDTH;
        if (area.bottom > SCREEN_HEIGHT)
            area.bottom = SCREEN_HEIGHT;
        if (area.left >= area.right || area.top >= area.bottom)
            return;
    }
    if (offscreen == NULL) {
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
        desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
        desc.dwWidth = SCREEN_WIDTH;
        desc.dwHeight = SCREEN_HEIGHT;
        if (directDraw->CreateSurface(&desc, &offscreen, NULL) != DD_OK)
            return;
    }
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    if (offscreen->Lock(NULL, &desc, 0, NULL) != DD_OK)
        return;
    for (y = area.top; y < area.bottom; ++y)
        memcpy((uchar *)desc.lpSurface + y * desc.lPitch + area.left * 2, s_aCanvas + y * SCREEN_WIDTH + area.left,
               (size_t)(area.right - area.left) * 2);
    CursorRect(&pointer);
    for (y = pointer.top > area.top ? pointer.top : area.top; s_pCursor && y < pointer.bottom && y < area.bottom; ++y) {
        const uchar *source = s_pCursor->bits + (y - s_nMouseY) * s_pCursor->row;
        ushort *to = (ushort *)((uchar *)desc.lpSurface + y * desc.lPitch);

        for (x = pointer.left > area.left ? pointer.left : area.left; x < pointer.right && x < area.right; ++x)
            if (source[x - s_nMouseX] != 0)
                to[x] = s_aCursorPixel[source[x - s_nMouseX]];
    }
    offscreen->Unlock(NULL);
    primary->BltFast((DWORD)area.left, (DWORD)area.top, offscreen, &area, DDBLTFAST_WAIT);
}

static void SetPalette(void)
{
    int i;

    s_bRGB555 = ThiefDDrawIsRGB555();
    for (i = 0; i < 256; ++i)
        s_aPixel[i] = Pack(s_aPalette[i * 3], s_aPalette[i * 3 + 1], s_aPalette[i * 3 + 2]);
}

static int Inside(const RECT *rect, int x, int y)
{
    return x >= rect->left && x < rect->right && y >= rect->top && y < rect->bottom;
}

static void LoadAnims(cZipStorage *zip, sMenuAnim *anims, int *count)
{
    long size;
    char *text = (char *)ReadResource(zip, NULL, "MAINM.STR", &size), list[128], value[64], name[32], mode;
    char *word;
    float fps;
    int n;

    *count = 0;
    if (text == NULL)
        return;
    FindString(text, "list", list, sizeof(list));
    for (word = strtok(list, " "); word != NULL && *count < 4; word = strtok(NULL, " ")) {
        sMenuAnim *anim = &anims[*count];

        memset(anim, 0, sizeof(*anim));
        mode = 'l';
        if (!FindString(text, word, value, sizeof(value)) ||
            sscanf(value, "%d,%d %f %c", &anim->x, &anim->y, &fps, &mode) < 3 || fps <= 0)
            continue;
        for (n = 0; n < 16; ++n) {
            sprintf(name, "%s_%d.PCX", word, n + 1);
            // The logo (main_1) is localized; the first missing frame ends
            // the animation.
            anim->frame[n] = ReadPcx(zip, strcmp(word, "main") == 0 ? "german" : NULL, name, NULL, n > 0);
            if (anim->frame[n] == NULL)
                break;
        }
        anim->frames = n;
        anim->pingPong = mode == 'r';
        anim->step = 1;
        anim->period = (DWORD)(1000.0f / fps);
        if (n > 0)
            ++*count;
    }
    f_free(text);
}

// Advances the animations; 1 if a frame changed.
static int StepAnims(sMenuAnim *anims, int count, DWORD now)
{
    int i, changed = 0;

    for (i = 0; i < count; ++i) {
        sMenuAnim *anim = &anims[i];

        if (anim->frames < 2 || now < anim->next)
            continue;
        anim->next = now + anim->period;
        if (anim->pingPong) {
            if (anim->current + anim->step < 0 || anim->current + anim->step >= anim->frames)
                anim->step = -anim->step;
            anim->current += anim->step;
        } else {
            anim->current = (anim->current + 1) % anim->frames;
        }
        changed = 1;
    }
    return changed;
}

static void FreeAnims(sMenuAnim *anims, int count)
{
    int i, n;

    for (i = 0; i < count; ++i)
        for (n = 0; n < anims[i].frames; ++n)
            s_Mem.Free(anims[i].frame[n]);
}

// One panel: background, animations and texts, until a button is chosen.
// Returns the button index or -1 for Escape/quit.
static int RunPanel(IDirectDraw *directDraw, IDirectDrawSurface *primary, sMenuAnim *anims, int animCount,
                    sMenuText *texts, int textCount, const int *buttons, int buttonCount, int selected)
{
    MSG message;
    int hover = -1, result = -2, dirty = 1, i, x, y;
    DWORD shown = 0;

    while (result == -2) {
        while (result == -2 && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            switch (message.message) {
            case WM_QUIT:
                PostQuitMessage((int)message.wParam);
                result = -1;
                break;
            case WM_KEYDOWN:
                if (message.wParam == VK_ESCAPE)
                    result = -1;
                break;
            case WM_MOUSEMOVE:
            case WM_LBUTTONDOWN:
                x = (short)LOWORD(message.lParam);
                y = (short)HIWORD(message.lParam);
                if (x != s_nMouseX || y != s_nMouseY) {
                    RECT before, after;

                    CursorRect(&before);
                    s_nMouseX = x;
                    s_nMouseY = y;
                    CursorRect(&after);
                    // Only the pointer's old and new squares, unless the
                    // whole panel is redrawn anyway.
                    if (!dirty) {
                        Show(directDraw, primary, &before);
                        Show(directDraw, primary, &after);
                        shown = GetTickCount();
                    }
                }
                for (i = buttonCount - 1; i >= 0 && !Inside(&texts[buttons[i]].rect, x, y); --i)
                    ;
                if (i != hover) {
                    hover = i;
                    dirty = 1;
                }
                if (message.message == WM_LBUTTONDOWN && i >= 0)
                    result = buttons[i];
                break;
            default:
                TranslateMessage(&message);
                DispatchMessageA(&message);
                break;
            }
        }
        if (StepAnims(anims, animCount, GetTickCount()))
            dirty = 1;
        // The game presents every frame; a still panel is shown again every
        // 100 ms (the autotest's script and "shot" follow the presents).
        if (!dirty && GetTickCount() - shown >= 100) {
            ThiefDDrawInvalidate();
            shown = GetTickCount();
        }
        if (dirty) {
            shown = GetTickCount();
            ConvertBitmap(s_aPanel, SCREEN_WIDTH, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0);
            for (i = 0; i < animCount; ++i) {
                const grs_bitmap *frame = anims[i].frame[anims[i].current];

                ConvertBitmap(frame->bits, frame->row, frame->w, frame->h, anims[i].x, anims[i].y);
            }
            for (i = 0; i < textCount; ++i) {
                int colour = 0, b;

                for (b = 0; b < buttonCount; ++b)
                    if (buttons[b] == i && b == hover)
                        colour = 1;
                if (i == selected)
                    colour = 2;
                DrawText(&texts[i], colour);
            }
            Show(directDraw, primary, NULL);
            dirty = 0;
        }
        Sleep(10);
    }
    return result;
}

// Panel strings: the rectangles' texts in the string file's order.
static int LoadPanel(cZipStorage *zip, const char *name, const char *const *keys, const int *fonts, int count,
                     sMenuText *texts)
{
    char file[32];
    long size;
    char *strings;
    RECT rects[8];
    grs_bitmap *bm;
    int i;

    sprintf(file, "%s.PCX", name);
    bm = ReadPcx(zip, NULL, file, s_aPalette);
    if (bm == NULL)
        return 0;
    memset(s_aPanel, 0, sizeof(s_aPanel));
    CopyBitmap(s_aPanel, bm, 0, 0);
    s_Mem.Free(bm);
    SetPalette();
    sprintf(file, "%sR.BIN", name);
    if (ReadRects(zip, file, rects, count) < count)
        return 0;
    sprintf(file, "%s.STR", name);
    strings = (char *)ReadResource(zip, "german", file, &size);
    for (i = 0; i < count; ++i) {
        texts[i].font = fonts[i];
        texts[i].rect = rects[i];
        if (strings == NULL || !FindString(strings, keys[i], texts[i].text, sizeof(texts[i].text)))
            texts[i].text[0] = 0;
    }
    f_free(strings);
    return 1;
}

int StandInMenus(IDirectDraw *directDraw, IDirectDrawSurface *primary, cZipStorage *zip, void (*playIntro)(void), int *difficulty)
{
    static const char *const mainKeys[] = { "new_game", "load_game", "options", "credits", "intro", "quit" };
    static const int mainFonts[] = { 0, 0, 0, 0, 0, 0 };
    static const int mainButtons[] = { 0, 1, 2, 3, 4, 5 };
    static const char *const newKeys[] = { "difficulty", "diff_0", "diff_1", "diff_2",
                                           "start_training", "skip_training", "options", "cancel" };
    static const int newFonts[] = { 0, 1, 1, 1, 0, 0, 0, 0 };
    static const int newButtons[] = { 1, 2, 3, 4, 5, 6, 7 };
    sMenuText texts[8];
    sMenuAnim anims[4];
    int animCount = 0, choice, mission = -1, i;
    uchar cursorPalette[768];
    POINT position;

    if (!LoadFont(zip, "FONTAA36.FON", &s_aFont[0]) || !LoadFont(zip, "FONTAA20.FON", &s_aFont[1]))
        return 0;
    s_bRGB555 = ThiefDDrawIsRGB555();
    memset(cursorPalette, 0, sizeof(cursorPalette));
    s_pCursor = ReadPcx(zip, NULL, "CURSOR.PCX", cursorPalette);
    for (i = 0; i < 256; ++i)
        s_aCursorPixel[i] = Pack(cursorPalette[i * 3], cursorPalette[i * 3 + 1], cursorPalette[i * 3 + 2]);
    if (GetCursorPos(&position)) {
        s_nMouseX = (int)position.x;
        s_nMouseY = (int)position.y;
    }
    *difficulty = 0;
    while (mission < 0) {
        // cMainMenu::OnButtonList (0x00590B50).
        if (!LoadPanel(zip, "MAIN", mainKeys, mainFonts, 6, texts)) {
            mission = 0;
            break;
        }
        LoadAnims(zip, anims, &animCount);
        choice = RunPanel(directDraw, primary, anims, animCount, texts, 6, mainButtons, 6, -1);
        FreeAnims(anims, animCount);
        animCount = 0;
        ThiefLogAlways("menu: main menu %s", choice >= 0 ? mainKeys[choice] : "escape");
        if (choice < 0 || choice == 5) {
            mission = 0;
        } else if (choice == 4) {
            playIntro();
        } else if (choice == 0) {
            // cNewGame::OnButtonList (0x00591040).
            if (!LoadPanel(zip, "NEWGAME", newKeys, newFonts, 8, texts)) {
                mission = 0;
                break;
            }
            do {
                choice = RunPanel(directDraw, primary, anims, 0, texts, 8, newButtons, 7, 1 + *difficulty);
                if (choice >= 1 && choice <= 3)
                    *difficulty = choice - 1;
            } while ((choice >= 1 && choice <= 3) || choice == 6);
            ThiefLogAlways("menu: new game %s, difficulty %d", choice >= 0 ? newKeys[choice] : "escape",
                           *difficulty);
            if (choice == 4)
                mission = 1;
            else if (choice == 5)
                mission = 2;
        } else {
            ThiefLogAlways("menu: %s is not reconstructed", mainKeys[choice]);
        }
    }
    if (s_pCursor != NULL)
        s_Mem.Free(s_pCursor);
    s_pCursor = NULL;
    f_free(s_aFont[0].data);
    f_free(s_aFont[1].data);
    memset(s_aFont, 0, sizeof(s_aFont));
    return mission;
}
