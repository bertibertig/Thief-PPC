// Thief PPC: movie.cpp (src\movie.cpp), the synchronous movie player the
// movie loop client calls. The original takes the application's
// IMoviePlayer1 (tech actmovie: DirectShow and Intel's Indeo 5 codec),
// checks the file with cFileSpec, pushes the visible canvas, opens the
// movie into the 640x480 canvas rectangle, plays it skippable (Play(1))
// and closes it. The port plays it through the platform's movie player
// (Platform/thief_movie.cpp) with the same rectangle and skip rule.

#include "movie.h"

#include "thief_movie.h"
#include "thief_platform.h"
#include "win32.h"

// Dromed.exe 0x00423B10
int MoviePlaySynchronous(const char *name)
{
    RECT canvas = { 0, 0, 640, 480 };

    if (GetFileAttributesA(name) == INVALID_FILE_ATTRIBUTES) {
        ThiefLogAlways("movie: %s not found", name);
        return 0;
    }
    return ThiefMoviePlay(name, &canvas, 0) ? 1 : 0;
}

// Dromed.exe 0x00423C10: stops and closes the player at shutdown. The
// platform player is only alive inside ThiefMoviePlay.
void MovieOnExit(void)
{
}
