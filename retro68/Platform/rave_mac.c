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
