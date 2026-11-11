// Thief PPC: src\framewrk\dbasemsg.h: the database message (kMsgLoad,
// 0x80000) dbfile.cpp sends to the loop clients. The data is
// { msg, file }: the low byte of msg is the kind, the bits above it the
// partitions being loaded or saved (database partitions from bit 16,
// object partitions in bits 8..15).
#ifndef DBASEMSG_H
#define DBASEMSG_H

#include "looptype.h"
#include "objtype.h"

struct ITagFile;

#define kMsgDatabase kMsgLoad

enum {
    kDatabaseReset = 0,
    kDatabaseLoad = 1,
    kDatabaseSave = 2,
    kDatabaseDefault = 3,
    kDatabasePostLoad = 4
};
#define DB_MSG(m) ((m) & 0xFF)

// Database partitions.
enum {
    kDBMission = 0x10000,
    kDBMap = 0x20000,
    kDBGameSys = 0x40000
};

// What a file holds (its FILE_TYPE block).
typedef ulong edbFiletype;
enum {
    kFiletypeMIS = kDBMission | kObjPartConcrete | kObjPartMission,   // 0x11100
    kFiletypeMAP = kDBMap | kObjPartConcrete | kObjPartTerrain,       // 0x20900
    kFiletypeGAM = kDBGameSys | kObjPartAbstract,                     // 0x40200
    kFiletypeAll = kFiletypeMIS | kFiletypeMAP | kFiletypeGAM | kObjParts | kObjConcreteSubparts // 0x71F00
};

struct sDatabaseMsg {
    ulong msg;      // kind | partitions
    ITagFile *file; // load and save
};

#endif
