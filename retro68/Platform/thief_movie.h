/* Thief PPC: the movie player that stands in for the tech library
 * actmovie (cActiveMoviePlayer1, DirectShow with Intel's Indeo 5 codec and
 * a renderer drawing into the game's canvas). The game's movies are AVI
 * files with Indeo 5 video (IV50, 320x240, 15 fps) and 8-bit stereo PCM
 * at 22050 Hz: the AVI is read with avi.c, the video decoded with FFmpeg's
 * Indeo 5 decoder (third_party/indeo), stretched into the target rectangle
 * of the screen and presented frame by frame on time; the sound goes to a
 * Sound Manager channel (nothing on the host). */
#ifndef THIEF_THIEF_MOVIE_H
#define THIEF_THIEF_MOVIE_H

#include "win32.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Plays the movie at a Windows path into the rectangle (640x480 for the
   game: twice the movie's size) and returns when it ends, or when a key
   or mouse button is pressed unless unskippable (actmovie's Play loop).
   0 if the file cannot be played. */
int ThiefMoviePlay(const char *windowsPath, const RECT *target, int unskippable);

#ifdef __cplusplus
}
#endif

#endif
