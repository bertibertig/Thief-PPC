/* Thief PPC: the RAVE device on the Mac (thief_rave.h). QuickDraw 3D RAVE
 * ("QuickDraw(TM) 3D Accelerator") is imported weakly (CMakeLists.txt
 * builds a weak copy of the import library), so the program starts
 * without it and lgd3d falls back to software, as the original
 * does on a PC without Direct3D. */

#include <Quickdraw.h>
#include <RAVE.h>

#include "thief_rave.h"

/* Unresolved weak imports have a NULL address. */
extern __typeof(QADeviceGetFirstEngine) QADeviceGetFirstEngine __attribute__((weak));

int ThiefRaveDevice(TQADevice *device, int width, int height)
{
    (void)width;
    (void)height;
    if (QADeviceGetFirstEngine == NULL)
        return 0;
    device->deviceType = kQADeviceGDevice;
    device->device.gDevice = GetMainDevice();
    return device->device.gDevice != NULL;
}

void ThiefRaveRect(TQARect *rect, int width, int height)
{
    GDHandle device = GetMainDevice();
    Rect screen = (**device).gdRect;
    int left = (screen.right - screen.left - width) / 2, top = (screen.bottom - screen.top - height) / 2;

    if (left < 0)
        left = 0;
    if (top < 0)
        top = 0;
    /* Relative to the device. */
    rect->left = left;
    rect->top = top;
    rect->right = left + width;
    rect->bottom = top + height;
}
