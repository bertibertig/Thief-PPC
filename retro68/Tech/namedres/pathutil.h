// Thief PPC: x:\prj\tech\libsrc\namedres\pathutil: resource path helpers.
// Paths use '\' (or '/') as separator; a storage path ends with '\'.
#ifndef PATHUTIL_H
#define PATHUTIL_H

#include "lg.h"

// The first component of path with a '\' appended into top; rest points
// behind its separator (or at the terminator).
void GetPathTop(const char *path, char *top, const char **rest);
// Splits "a\b\name" into "a\b\" and "name" (a name of at most 31
// characters, a path of at most 0x220); FALSE when there is no path part.
uchar PathAndName(const char *full, char *path, char *name);
// A f_malloc copy with '/' turned into '\' and a '\' at the end.
void GetNormalizedPath(const char *path, char **normalized);

#endif
