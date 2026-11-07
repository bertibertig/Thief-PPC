// Thief PPC: x:\prj\tech\libsrc\namedres\pathutil.cpp.

#include "pathutil.h"

// Dromed.exe 0x00646510
void GetPathTop(const char *path, char *top, const char **rest)
{
    size_t length = 0;

    if (path == NULL || top == NULL || rest == NULL)
        return;
    while (path[length] != 0 && path[length] != '\\' && path[length] != '/')
        ++length;
    memmove(top, path, length);
    top[length] = '\\';
    top[length + 1] = 0;
    *rest = path[length] == 0 ? path + length : path + length + 1;
}

// Dromed.exe 0x00646580
uchar PathAndName(const char *full, char *path, char *name)
{
    int length, slash;

    if (full == NULL || path == NULL || name == NULL)
        return 0;
    length = (int)strlen(full);
    *path = 0;
    *name = 0;
    if (length > 0x220)
        return 0;
    for (slash = length - 1; slash >= 0 && full[slash] != '\\' && full[slash] != '/'; --slash)
        ;
    if (length - slash > 0x20) {
        *path = 0;
        *name = 0;
        return 0;
    }
    memmove(name, full + slash + 1, (size_t)(length - slash));
    if (slash < 0)
        return 0;
    memmove(path, full, (size_t)slash + 1);
    path[slash + 1] = 0;
    return 1;
}

// Dromed.exe 0x00646630
void GetNormalizedPath(const char *path, char **normalized)
{
    size_t length;
    int addSlash;
    char *to;

    if (path == NULL) {
        *normalized = NULL;
        return;
    }
    length = strlen(path);
    addSlash = length == 0 || (path[length - 1] != '\\' && path[length - 1] != '/');
    to = (char *)f_malloc(length + (addSlash ? 2 : 1));
    *normalized = to;
    for (; *path != 0; ++path)
        *to++ = *path == '/' ? '\\' : *path;
    if (addSlash)
        *to++ = '\\';
    *to = 0;
}
