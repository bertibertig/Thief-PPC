/* Thief PPC: the device the hardware renderer (lgd3d, Direct3D 6 in the
 * original, RAVE in the port; docs/plan.md "Renderers") renders on.
 * Everything else, engine choice, draw context, textures and drawing,
 * lgd3d does with RAVE calls itself.
 *
 * Mac (rave_mac.c): the main GDevice, when QuickDraw 3D RAVE is installed
 * (weak import: Macs without it run the software renderer). Host
 * (rave_host.c, Platform/rave-host/RAVE.h): a memory device of the given
 * size and one software engine. */
#ifndef THIEF_RAVE_H
#define THIEF_RAVE_H

#include <RAVE.h>
#ifdef macintosh
#include <QD3DAcceleration.h>          /* kQAVendor_xxx, kQAEngine_xxx */
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Fills device for a width x height draw context; 0 when there is no
   RAVE. */
int ThiefRaveDevice(TQADevice *device, int width, int height);
/* The draw context's rectangle on that device: where the shell shows a
   width x height picture unscaled (the whole screen when its mode is the
   game's, ThiefShellHardwareDisplay; else its centre). */
void ThiefRaveRect(TQARect *rect, int width, int height);

/* The shell (sdl.c): 1 before the draw context is made, the display
   switched to the game's mode if it has one (the LCD stretches it, as the
   original's Direct3D full screen mode); 0 after it is gone, the
   desktop's mode back. */
void ThiefShellHardwareDisplay(int on);

#ifdef __cplusplus
}
#endif

#endif
