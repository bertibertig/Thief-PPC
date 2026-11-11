// Thief PPC: src\framewrk\dbfile.h: loading and saving the database. A
// file names the partitions it holds (FILE_TYPE); dbLoad resets the
// database, loads the file's parts, finds the game system (GAM_FILE) and
// the map (MAP_FILE) a mission refers to, and post-loads every part, all
// through database messages (dbasemsg.h) to the loop clients.
#ifndef DBFILE_H
#define DBFILE_H

#include "dbasemsg.h"
#include "tagfile.h"

// Opens the files dbLoad and dbMergeLoad name, in place of TagFileOpen
// (the game's loading screen uses one). Slot 1 of the vtable.
class cDBFileFactory {
public:
    virtual ~cDBFileFactory() {}
    virtual ITagFile *Open(const char *name, TagFileOpenMode mode) = 0;
};

// The file through save_dir, then load_path; buf gets the path.
int dbFind(const char *name, char *buf);
void dbCurrentFile(char *buf, int len);
// TRUE if the file has a MIS_HEADER (files without FILE_TYPE): the
// mission's name and its game system's file name, 256 characters each.
int ReadMissionHeader(ITagFile *file, char *name, char *gamesys);
ITagFile *dbOpenFile(const char *name, TagFileOpenMode mode);
cDBFileFactory *dbSetFileFactory(cDBFileFactory *factory);

// The partitions of filetype that were saved or loaded; 0 on failure.
edbFiletype dbSave(const char *name, edbFiletype filetype);
edbFiletype dbSaveTagFile(ITagFile *file, edbFiletype filetype);
edbFiletype dbLoad(const char *name, edbFiletype filetype);
edbFiletype dbMergeLoad(const char *name, edbFiletype filetype);
edbFiletype dbLoadTagFile(ITagFile *file, edbFiletype filetype);
edbFiletype dbMergeLoadTagFile(ITagFile *file, edbFiletype filetype);
void dbReset(void);
void dbBuildDefault(void);

// The game system's file name dbMergeLoadTagFile found last (the port's
// accessor for 0x007B2630).
const char *dbGameSysName(void);

#endif
