// Thief PPC: x:\prj\tech\libsrc\lg\datapath.cpp. File names are Windows
// paths; fopen is the platform layer's (thief_crt.h) and the existence
// test goes through GetFileAttributesA instead of _findfirst.

#include <stdio.h>
#include <string.h>

#include "datapath.h"
#include "thief_crt.h"
#include "win32.h"

// Dromed.exe 0x005D23A0
void DatapathFree(Datapath *pdp)
{
    int i;

    for (i = 0; i < pdp->numDatapaths; ++i)
        if (pdp->datapath[i] != NULL)
            f_free(pdp->datapath[i]);
    memset(pdp, 0, sizeof(*pdp));
}

// Dromed.exe 0x005D23E0
FILE *DatapathOpen(Datapath *pdp, const char *fname, const char *mode)
{
    char buff[128];
    FILE *file;
    int i;

    pdp->last = 0;
    if (!pdp->noCurrent) {
        file = fopen(fname, mode);
        if (file != NULL)
            return file;
    }
    for (i = 0; i < pdp->numDatapaths; ++i) {
        strcpy(buff, pdp->datapath[i]);
        strcat(buff, fname);
        file = fopen(buff, mode);
        if (file != NULL) {
            pdp->last = (uchar)(i + 1);
            return file;
        }
    }
    return NULL;
}

static bool Exists(const char *name)
{
    return GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES;
}

// Dromed.exe 0x005D2640: the first existing "<dir><fname>" (current
// directory first) into buff. A name that does not fit is reported and
// the (unchanged) buffer is tested anyway, as in the original.
bool DatapathFind(Datapath *pdp, const char *fname, char *buff, int buflen)
{
    int i;

    for (i = -1; i < pdp->numDatapaths; ++i) {
        if (i == -1) {
            if (pdp->noCurrent)
                continue;
            if (strlen(fname) < (size_t)buflen)
                strcpy(buff, fname);
            else
                ThiefLogAlways("DatapathFind: buff len of %d exceeded by %d (%s)", buflen,
                               (int)strlen(fname), fname);
        } else {
            size_t length = strlen(fname) + strlen(pdp->datapath[i]);

            if (length < (size_t)buflen) {
                strcpy(buff, pdp->datapath[i]);
                strcat(buff, fname);
            } else {
                ThiefLogAlways("DatapathFind: buff len of %d exceeded by %d (%s%s)", buflen,
                               (int)length, pdp->datapath[i], fname);
            }
        }
        if (Exists(buff))
            return TRUE;
    }
    *buff = 0;
    return FALSE;
}

// Dromed.exe 0x005D2800: directories separated by '+' or ';'.
bool DatapathAdd(Datapath *pdp, const char *paths)
{
    char dir[128];
    const char *plus, *semicolon, *end;
    bool added = FALSE;

    if (paths == NULL || *paths == 0)
        return FALSE;
    for (;;) {
        plus = strchr(paths, '+');
        semicolon = strchr(paths, ';');
        end = semicolon;
        if (plus != NULL && (semicolon == NULL || plus <= semicolon))
            end = plus;
        if (end == NULL)
            break;
        strncpy(dir, paths, (size_t)(end - paths));
        dir[end - paths] = 0;
        added |= DatapathAddDir(pdp, dir);
        paths = end + 1;
        if (*paths == 0)
            return added;
    }
    added |= DatapathAddDir(pdp, paths);
    return added;
}

// Dromed.exe 0x005D28C0: append a directory, with a '\' added unless it
// ends in '/', '\' or ':'.
bool DatapathAddDir(Datapath *pdp, const char *path)
{
    size_t length;
    int separator = 0;
    char *copy;

    if (pdp->numDatapaths == NUM_DATAPATHS || path == NULL)
        return FALSE;
    length = strlen(path);
    if (path[length - 1] != '/' && path[length - 1] != '\\' && path[length - 1] != ':')
        separator = 1;
    copy = (char *)f_malloc(length + 1 + separator);
    strcpy(copy, path);
    if (separator)
        strcat(copy, "\\");
    pdp->datapath[pdp->numDatapaths++] = copy;
    return TRUE;
}

// Dromed.exe 0x005D2970
const char *DatapathLastPath(Datapath *pdp)
{
    if (pdp->last != 0)
        return pdp->datapath[pdp->last - 1];
    return "";
}

// Dromed.exe 0x005D2990
void DatapathCopy(Datapath *pdpDst, const Datapath *pdpSrc)
{
    int i;

    *pdpDst = *pdpSrc;
    for (i = 0; i < pdpSrc->numDatapaths; ++i) {
        pdpDst->datapath[i] = (char *)f_malloc(strlen(pdpSrc->datapath[i]) + 1);
        strcpy(pdpDst->datapath[i], pdpSrc->datapath[i]);
    }
}
