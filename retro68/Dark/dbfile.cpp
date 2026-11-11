// Thief PPC: src\framewrk\dbfile.cpp: loading and saving the database.
//
// A load is a reset, then a load and a post-load message for each part
// the file holds or names, then a post-load for the parts nothing
// supplied and a final post-load without partitions. The parts are the
// game system (kFiletypeGAM, from the file itself or from the file its
// GAM_FILE block names) and the mission (kFiletypeMIS | kFiletypeMAP).
//
// Left out: the editor's commands (save_world, load_file, load_gamesys,
// new_world, the loop-mode noise; dbfile_setup_commands) and with them
// the hook load_file sets for a file dbFind cannot find (0x007B2834).
// The editor's status bar (status.cpp, Status/StatusField) becomes the
// debug log.

#include "dbfile.h"

#include <stdio.h>
#include <string.h>

#include "appagg.h"
#include "cfgtool.h"
#include "config.h"
#include "dispatch.h"
#include "simman.h"
#include "thief_platform.h"

// The sim manager's ID (simman.cpp follows with critical-path step 2).
DEFINE_LG_GUID(IID_ISimManager, 0x319);

static char gCurrentFile[256];     // 0x007B2530
static char gGameSysName[256];     // 0x007B2630
static char gMapName[256];         // 0x007B2730
static cDBFileFactory *gpFactory;  // 0x007B2830

static const TagVersion kFileTypeVersion = { 0, 1 };    // 0x006A04E8
static const TagVersion kMissionHeaderVersion = { 0, 1 }; // 0x006A04D0
static const TagVersion kFileNameVersion = { 0, 1 };    // 0x0066F2F0

// 0x0066F2F8: the block that names the file of a part.
static const struct {
    edbFiletype filetype;
    TagFileTag tag;
} kFileNameTags[] = {
    { kFiletypeMIS, { "MIS_FILE" } },
    { kFiletypeMAP, { "MAP_FILE" } },
    { kFiletypeGAM, { "GAM_FILE" } },
    { 0, { "" } }
};

// 0x006A04F0, 0x006A04F8: the parts a load walks.
enum { kNumParts = 2 };
static const edbFiletype kPartMasks[kNumParts] = { kFiletypeGAM, kFiletypeMIS | kFiletypeMAP };
static const char *const kPartNames[kNumParts] = { "gamesys", "mission" };

// status.cpp, editor only.
static void Status(const char *text)
{
    ThiefLog("db: %s", text);
}

static void DispatchDatabase(ulong msg, ITagFile *file)
{
    sDatabaseMsg data;

    data.msg = msg;
    data.file = file;
    DispatchMsg(kMsgDatabase, (tLoopMessageData)&data);
}

// Dromed.exe 0x0040AE80: past the last ':', '/' and '\'.
static const char *FileNamePart(const char *path)
{
    static const char kSeparators[] = ":/\\";
    const char *s, *found;

    for (s = kSeparators; *s != '\0'; ++s) {
        found = strrchr(path, *s);
        if (found != NULL)
            path = found + 1;
    }
    return path;
}

// Dromed.exe 0x0040AB60
static int FindFile(char *buf, const char *name)
{
    if (find_file_in_config_path(buf, name, "save_dir"))
        return TRUE;
    return find_file_in_config_path(buf, name, "load_path");
}

// Dromed.exe 0x0040AB30
int dbFind(const char *name, char *buf)
{
    char path[256];

    if (buf == NULL)
        buf = path;
    return FindFile(buf, name);
}

// Dromed.exe 0x0040ABA0
void dbCurrentFile(char *buf, int len)
{
    strncpy(buf, gCurrentFile, len);
}

const char *dbGameSysName(void)
{
    return gGameSysName;
}

// Dromed.exe 0x0040ABC0. Port guard: 1.37 copies the name even when the
// caller (dbMergeLoadTagFile) passes NULL for it.
int ReadMissionHeader(ITagFile *file, char *name, char *gamesys)
{
    static const TagFileTag tag = { "MIS_HEADER" };
    TagVersion version = kMissionHeaderVersion;
    char header[0x200];

    if (file->OpenBlock(&tag, &version) < 0)
        return FALSE;
    memset(header, 0, sizeof(header));
    file->Read(header, sizeof(header));
    header[0xFF] = '\0';
    header[0x1FF] = '\0';
    if (name != NULL)
        strcpy(name, header);
    if (gamesys != NULL)
        strcpy(gamesys, header + 0x100);
    file->CloseBlock();
    return TRUE;
}

// Dromed.exe 0x0040AC80
ITagFile *dbOpenFile(const char *name, TagFileOpenMode mode)
{
    if (gpFactory != NULL)
        return gpFactory->Open(name, mode);
    return TagFileOpen(name, mode);
}

// Dromed.exe 0x0040ACB0
cDBFileFactory *dbSetFileFactory(cDBFileFactory *factory)
{
    cDBFileFactory *old = gpFactory;

    gpFactory = factory;
    return old;
}

// Dromed.exe 0x0040AD20: the name with ".MIS" when it has no extension
// (attachPostfix), below save_dir (default ".") unless it is a full path.
static void SavePath(char *buf, const char *name)
{
    char dir[256], file[256];

    strncpy(file, name, sizeof(file) - 5);
    file[sizeof(file) - 5] = '\0';
    if (strchr(FileNamePart(file), '.') == NULL)
        strcat(file, ".MIS");
    memset(dir, 0, sizeof(dir));
    strcpy(dir, ".");
    config_get_raw("save_dir", dir, sizeof(dir));
    if (file[0] == '\\' || file[0] == '/' || strchr(file, ':') != NULL)
        strcpy(buf, file);
    else
        sprintf(buf, "%.120s\\%.120s", dir, file);
}

// Dromed.exe 0x0040AFD0: the block that names the file of exactly these
// partitions, NULL if none does.
static const TagFileTag *FileNameTag(edbFiletype filetype)
{
    int i;

    for (i = 0; kFileNameTags[i].filetype != 0; ++i) {
        if (kFileNameTags[i].filetype == filetype)
            return &kFileNameTags[i].tag;
    }
    return NULL;
}

// Dromed.exe 0x0040AEC0. FILE_TYPE is a little-endian u32.
static int WriteFileType(ITagFile *file, edbFiletype filetype)
{
    static const TagFileTag tag = { "FILE_TYPE" };
    TagVersion version = kFileTypeVersion;
    char bytes[4];

    if (file->OpenBlock(&tag, &version) < 0)
        return FALSE;
    ThiefWriteLE32((uchar *)bytes, filetype);
    file->Write(bytes, sizeof(bytes));
    file->CloseBlock();
    return TRUE;
}

// Dromed.exe 0x0040B520
static int ReadFileType(ITagFile *file, edbFiletype *filetype)
{
    static const TagFileTag tag = { "FILE_TYPE" };
    TagVersion version = kFileTypeVersion;
    uchar bytes[4];
    long got;

    if (file->OpenBlock(&tag, &version) < 0)
        return FALSE;
    got = file->Read((char *)bytes, sizeof(bytes));
    if (got == 4)
        *filetype = ThiefReadLE32(bytes);
    file->CloseBlock();
    return got == 4;
}

// Dromed.exe 0x0040AF20: the 256-character name block of a part.
static int WriteFileName(ITagFile *file, edbFiletype filetype, const char *name)
{
    const TagFileTag *tag = FileNameTag(filetype);
    TagVersion version = kFileNameVersion;
    char block[256];

    if (tag == NULL || file->OpenBlock(tag, &version) < 0)
        return FALSE;
    memset(block, 0, sizeof(block));
    strncpy(block, FileNamePart(name), sizeof(block));
    block[sizeof(block) - 1] = '\0';
    file->Write(block, sizeof(block));
    file->CloseBlock();
    return TRUE;
}

// Dromed.exe 0x0040B580
static int ReadFileName(ITagFile *file, edbFiletype filetype, char *name)
{
    const TagFileTag *tag = FileNameTag(filetype);
    TagVersion version = kFileNameVersion;
    char block[257];
    long got;

    if (tag == NULL || file->OpenBlock(tag, &version) < 0)
        return FALSE;
    memset(block, 0, sizeof(block));
    got = file->Read(block, 256);
    block[256] = '\0';
    strcpy(name, block);
    file->CloseBlock();
    return got == 256;
}

// Dromed.exe 0x0040B4B0: remembers the game system's name (the editor
// also shows it in status field 2).
static void SetGameSysName(const char *name)
{
    while (*name == ' ' || (*name >= '\t' && *name <= '\r'))
        ++name;
    strncpy(gGameSysName, FileNamePart(name), sizeof(gGameSysName) - 1);
}

// Dromed.exe 0x0040ACC0
edbFiletype dbSave(const char *name, edbFiletype filetype)
{
    char path[256];
    ITagFile *file;
    edbFiletype saved;

    SavePath(path, name);
    file = dbOpenFile(path, kTagOpenWrite);
    if (file == NULL)
        return 0;
    saved = dbSaveTagFile(file, filetype);
    file->Release();
    return saved;
}

// Dromed.exe 0x0040ADF0: a file without the game system or the map names
// the files they are in.
edbFiletype dbSaveTagFile(ITagFile *file, edbFiletype filetype)
{
    if (!WriteFileType(file, filetype))
        return 0;
    if ((filetype & kFiletypeGAM) == 0)
        WriteFileName(file, kFiletypeGAM, FileNamePart(gGameSysName));
    if ((filetype & kFiletypeMAP) == 0)
        WriteFileName(file, kFiletypeMAP, FileNamePart(gMapName));
    DispatchDatabase(filetype | kDatabaseSave, file);
    return filetype;
}

// Dromed.exe 0x0040B010. Port guard: with a file factory 1.37 takes the
// current file's name from a buffer it never filled; the port uses name.
edbFiletype dbLoad(const char *name, edbFiletype filetype)
{
    char path[256];
    ITagFile *file;
    edbFiletype loaded;

    if (gpFactory == NULL) {
        if (!FindFile(path, name)) {
            ThiefLogAlways("db: %s not found", name);
            return 0;
        }
        name = path;
    }
    file = dbOpenFile(name, kTagOpenRead);
    if (file == NULL) {
        ThiefLogAlways("db: cannot open %s", name);
        return 0;
    }
    loaded = dbLoadTagFile(file, filetype);
    strncpy(gCurrentFile, FileNamePart(name), sizeof(gCurrentFile) - 1);
    file->Release();
    return loaded;
}

// Dromed.exe 0x0040B0E0
edbFiletype dbMergeLoad(const char *name, edbFiletype filetype)
{
    char path[256];
    ITagFile *file;
    edbFiletype loaded;

    if (gpFactory == NULL) {
        if (!FindFile(path, name))
            return 0;
        name = path;
    }
    file = dbOpenFile(name, kTagOpenRead);
    if (file == NULL)
        return 0;
    loaded = dbMergeLoadTagFile(file, filetype);
    file->Release();
    return loaded;
}

// Dromed.exe 0x0040B170
edbFiletype dbLoadTagFile(ITagFile *file, edbFiletype filetype)
{
    edbFiletype loaded, missing;
    ISimManager *sim;

    DispatchDatabase(kDatabaseReset, NULL);
    loaded = dbMergeLoadTagFile(file, filetype);
    missing = ~loaded & kFiletypeAll;
    if (missing != 0)
        DispatchDatabase(missing | kDatabasePostLoad, NULL);
    DispatchDatabase(kDatabasePostLoad, NULL);
    // Port: the sim manager is not in the aggregate before step 2 of the
    // critical path.
    sim = (ISimManager *)AppGetAggregated(&IID_ISimManager);
    if (sim != NULL) {
        sim->SuspendSim();
        sim->Release();
    }
    return loaded;
}

// Dromed.exe 0x0040B210. The file's FILE_TYPE says what it holds (old
// files: a MIS_HEADER means a mission, else everything). A part the file
// does not hold is loaded from the file its name block names (the
// mission header's game system for the first part); when that cannot be
// found or opened, the load stops and returns 0.
edbFiletype dbMergeLoadTagFile(ITagFile *file, edbFiletype filetype)
{
    char names[kNumParts][256], path[256], text[256];
    int haveName[kNumParts] = { FALSE, FALSE };
    edbFiletype contents = 0, loaded = 0, part;
    ITagFile *partFile;
    int i, opened;

    memset(names, 0, sizeof(names));
    if (!ReadFileType(file, &contents)) {
        if (ReadMissionHeader(file, NULL, names[0])) {
            contents = kFiletypeMIS | kFiletypeMAP;
            haveName[0] = TRUE;
        } else {
            contents = kFiletypeAll;
        }
    }
    for (i = 0; i < kNumParts; ++i) {
        part = kPartMasks[i] & filetype;
        if (part == 0)
            continue;
        sprintf(text, "Loading %s", kPartNames[i]);
        Status(text);
        if ((part & ~contents & 0xFFFF0000) == 0) {
            file->AddRef();
            partFile = file;
        } else {
            partFile = NULL;
            opened = FALSE;
            memset(path, 0, sizeof(path));
            if (!haveName[i])
                haveName[i] = ReadFileName(file, part, names[i]);
            if (haveName[i] && FindFile(path, names[i])) {
                partFile = dbOpenFile(path, kTagOpenRead);
                opened = partFile != NULL;
                strcpy(names[i], FileNamePart(path));
            }
            if (!opened) {
                sprintf(text, "Failed to open %s file %.200s", kPartNames[i], path);
                Status(text);
                loaded = 0;
                break;
            }
        }
        DispatchDatabase(part | kDatabaseLoad, partFile);
        if (partFile != NULL)
            partFile->Release();
        DispatchDatabase(part | kDatabasePostLoad, NULL);
        loaded |= part;
    }
    if (haveName[0])
        SetGameSysName(names[0]);
    return loaded;
}

// Dromed.exe 0x0040B640
void dbReset(void)
{
    DispatchDatabase(kDatabaseReset, NULL);
    SetGameSysName("");
    if (config_get_raw("world", NULL, 0))
        config_unset("world");
}

// Dromed.exe 0x0040B6B0
void dbBuildDefault(void)
{
    dbReset();
    DispatchDatabase(kDatabaseDefault, NULL);
}
