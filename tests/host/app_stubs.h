// Thief PPC host tests: the application's own functions appcore.cpp's
// _AppMain and AppOnExit call (initedit.cpp and main.cpp in the game).
// The tests build their aggregate by hand and never call _AppMain.
#ifndef APP_STUBS_H
#define APP_STUBS_H

long AppCreateObjects(int, const char *[])
{
    return 0;
}
long AppInit(void)
{
    return 0;
}
long AppMain(int, const char *[])
{
    return 0;
}
long AppExit(void)
{
    return 0;
}

#endif
