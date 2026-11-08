// Thief PPC: stand-in for the main menu and New Game screen (see
// UnportedMenu.cpp).
#ifndef THIEF_UNPORTED_MENU_H
#define THIEF_UNPORTED_MENU_H

#include "ddraw.h"

class cZipStorage;

// Runs the main menu and the New Game screen on the 16-bit primary with
// intrface.crf's resources; "Einleitung" calls playIntro. Returns the
// mission to start (1 Start Training, 2 Skip Training) with the chosen
// difficulty (0..2), or 0 to quit.
int StandInMenus(IDirectDraw *directDraw, IDirectDrawSurface *primary, cZipStorage *zip, void (*playIntro)(void),
                 int *difficulty);

#endif
