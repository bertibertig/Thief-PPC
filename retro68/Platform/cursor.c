/* Thief PPC: Windows mouse pointers in software. GfxEngine.dll shows the
 * game's pointers as Windows cursors (32x32 monochrome RT_CURSOR
 * resources; LoadCursorA, SetCursor, SetClassLong, ShowCursor). Mac OS 9
 * cursors are 16x16, so the shell draws the pointer into the picture it
 * presents instead: before a picture goes to the screen the pointer is
 * drawn into it, the pixels under it are kept and put back afterwards,
 * so the game's surfaces never see it. Mouse moves between pictures
 * present only the pointer's old and new 32x32 squares (sdl.c).
 *
 * The images come from the user's own GfxEngine.dll, extracted at bundle
 * time into ThiefCursors.dat (tools/make_cursors.py). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "thief_platform.h"

int ThiefDDrawIsRGB555(void);

typedef struct ThiefCursor {
    unsigned int id;          /* the cursor group's resource id */
    int hotX, hotY;
    unsigned long mask[32];   /* AND rows, bit 31 = leftmost pixel */
    unsigned long image[32];  /* XOR rows: white */
} ThiefCursor;

static ThiefCursor *gCursors;
static unsigned int gCursorTotal;
static int gLoaded;
static ThiefCursor *gCurrent;    /* SetCursor */
static ThiefCursor *gClassCursor;  /* SetClassLong(GCL_HCURSOR) */
static int gShowCount;        /* ShowCursor: shown while >= 0 */
static int gChanged;          /* shape or visibility changed */

/* What the pointer covers while it is drawn into a picture. */
static unsigned short gUnder[32 * 32];
static RECT gUnderRect;
static int gDrawn;

static void LoadCursors(void)
{
    unsigned char header[10], entry[8 + 256];
    unsigned int index, row;
    FILE *file;

    gLoaded = 1;
    if ((file = ThiefFOpen("ThiefCursors.dat", "rb")) == NULL) {
        ThiefLogAlways("cursor: ThiefCursors.dat missing (tools/make_cursors.py); no mouse pointer");
        return;
    }
    if (fread(header, 1, sizeof(header), file) != sizeof(header) || memcmp(header, "ThiefCU", 4) != 0 ||
        ThiefReadLE32(header + 4) != 1) {
        ThiefLogAlways("cursor: ThiefCursors.dat has an unknown format");
        fclose(file);
        return;
    }
    gCursorTotal = ThiefReadLE16(header + 8);
    gCursors = (ThiefCursor *)calloc(gCursorTotal, sizeof(ThiefCursor));
    for (index = 0; gCursors != NULL && index < gCursorTotal; ++index) {
        ThiefCursor *cursor = &gCursors[index];

        if (fread(entry, 1, sizeof(entry), file) != sizeof(entry)) {
            gCursorTotal = index;
            break;
        }
        cursor->id = ThiefReadLE16(entry);
        cursor->hotX = ThiefReadLE16(entry + 2);
        cursor->hotY = ThiefReadLE16(entry + 4);
        for (row = 0; row < 32; ++row) {
            cursor->mask[row] = ThiefReadLE32(entry + 8 + row * 4);
            cursor->image[row] = ThiefReadLE32(entry + 8 + 128 + row * 4);
        }
    }
    fclose(file);
    ThiefLog("cursor: %u pointers loaded", gCursorTotal);
}

/* A resource id (MAKEINTRESOURCE) of the game's cursors; the system
   cursors (no instance) are not drawn. */
HCURSOR LoadCursorA(HINSTANCE instance, LPCSTR name)
{
    unsigned long id = (unsigned long)name;
    unsigned int index;

    if (!gLoaded)
        LoadCursors();
    if (instance == NULL || id > 0xFFFF) {
        ThiefLog("cursor: system cursor %lu not available", id);
        return NULL;
    }
    for (index = 0; index < gCursorTotal; ++index)
        if (gCursors[index].id == id)
            return (HCURSOR)&gCursors[index];
    ThiefLog("cursor: no pointer %lu in ThiefCursors.dat", id);
    return NULL;
}

HCURSOR SetCursor(HCURSOR cursor)
{
    ThiefCursor *previous = gCurrent;

    if (cursor != (HCURSOR)previous)
        gChanged = 1;
    gCurrent = (ThiefCursor *)cursor;
    return (HCURSOR)previous;
}

HCURSOR GetCursor(void)
{
    return (HCURSOR)gCurrent;
}

/* The display counter as Windows keeps it: shown while it is >= 0. */
int ShowCursor(BOOL show)
{
    int before = gShowCount >= 0;

    gShowCount += show ? 1 : -1;
    if ((gShowCount >= 0) != before)
        gChanged = 1;
    return gShowCount;
}

/* Only the class cursor is kept; Windows shows it when the pointer
   enters the window, the game sets the same one with SetCursor. */
DWORD SetClassLongA(HWND window, int index, LONG value)
{
    DWORD previous = 0;

    (void)window;
    if (index == GCL_HCURSOR) {
        previous = (DWORD)gClassCursor;
        gClassCursor = (ThiefCursor *)value;
    } else {
        ThiefLog("cursor: SetClassLongA index %d ignored", index);
    }
    return previous;
}

int ThiefCursorVisible(void)
{
    return gCurrent != NULL && gShowCount >= 0;
}

int ThiefCursorTakeChange(void)
{
    int changed = gChanged;

    gChanged = 0;
    return changed;
}

/* The square the pointer covers with its hot spot at x, y, clipped to the
   picture; 0 when nothing of it is inside or it is hidden. */
int ThiefCursorBounds(int x, int y, int width, int height, RECT *area)
{
    if (!ThiefCursorVisible())
        return 0;
    area->left = x - gCurrent->hotX;
    area->top = y - gCurrent->hotY;
    area->right = area->left + 32;
    area->bottom = area->top + 32;
    if (area->left < 0)
        area->left = 0;
    if (area->top < 0)
        area->top = 0;
    if (area->right > width)
        area->right = width;
    if (area->bottom > height)
        area->bottom = height;
    return area->left < area->right && area->top < area->bottom;
}

/* Draws the pointer into a 16-bit picture as Windows does (screen AND
   mask XOR image), keeping what it covers for ThiefCursorUndraw. */
int ThiefCursorDraw(unsigned short *pixels, unsigned int pitch, int width, int height, int x, int y,
                 RECT *area)
{
    unsigned short white = ThiefDDrawIsRGB555() ? 0x7FFF : 0xFFFF;
    int row, column, left, top;

    gDrawn = 0;
    if (pixels == NULL || !ThiefCursorBounds(x, y, width, height, area))
        return 0;
    left = x - gCurrent->hotX;
    top = y - gCurrent->hotY;
    for (row = area->top; row < area->bottom; ++row) {
        unsigned short *line = (unsigned short *)((unsigned char *)pixels + row * pitch);
        unsigned short *under = gUnder + (row - area->top) * 32;
        unsigned long mask = gCurrent->mask[row - top], image = gCurrent->image[row - top];

        for (column = area->left; column < area->right; ++column) {
            unsigned long bit = 0x80000000UL >> (column - left);
            unsigned short pixel = line[column];

            *under++ = pixel;
            if (!(mask & bit))
                pixel = 0;
            if (image & bit)
                pixel ^= white;
            line[column] = pixel;
        }
    }
    gUnderRect = *area;
    gDrawn = 1;
    return 1;
}

void ThiefCursorUndraw(unsigned short *pixels, unsigned int pitch)
{
    int row;

    if (!gDrawn || pixels == NULL)
        return;
    for (row = gUnderRect.top; row < gUnderRect.bottom; ++row)
        memcpy((unsigned char *)pixels + row * pitch + gUnderRect.left * 2,
               gUnder + (row - gUnderRect.top) * 32,
               (size_t)(gUnderRect.right - gUnderRect.left) * 2);
    gDrawn = 0;
}
