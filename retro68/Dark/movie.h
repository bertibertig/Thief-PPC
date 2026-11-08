// Thief PPC: movie.h (src\movie.cpp), the synchronous movie player.
#ifndef THIEF_DARK_MOVIE_H
#define THIEF_DARK_MOVIE_H

// Plays the movie at a Windows path (found through movie_path) into the
// 640x480 canvas, skippable by a key or mouse button; 0 if the file is
// missing or cannot be played.
int MoviePlaySynchronous(const char *name);
void MovieOnExit(void);

#endif
