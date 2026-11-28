// Thief PPC: src\sim\roombase.h and roomsys.h: the room system's base
// types. A room is a box of six planes around a part of the level (the
// room brushes the designer drew, compiled into the mission's ROOM_DB
// block); its portals are the planes it shares with its neighbours. Each
// object with a position is in at most one room; when it moves into
// another, the room scripts get their enter/exit messages (rooms.cpp).
//
// 1.37 layouts (packed, 2-byte aligned): tPlane 16 bytes (normal, d), on
// disk the same. The port keeps its own member layouts; only the file
// format is 1.37's (re/formats/roomdb.md).
#ifndef ROOMBASE_H
#define ROOMBASE_H

#include <stddef.h>

#include "comtools.h"
#include "matrixs.h"
#include "objtype.h"

class cRoom;
class cRoomPortal;
class cRooms;

struct tPlane {
    mxs_vector normal;
    float d;
};

// A point is outside a plane when its distance is above this (1.37: the
// double 1e-4 at 0x00685608 and 0x00685A88).
#define ON_PLANE_EPSILON 0.0001

// Moves nelem elements of elsize bytes (1.37: whole structures at once).
// Port: the callers move one field type at a time (elsize 2 or 4) and
// the function converts each element between little-endian on disk and
// the host's order (roomloop.cpp RoomMove).
typedef void (*RoomReadWrite)(void *buf, size_t elsize, size_t nelem);

// TRUE when the watch wants the object (its room keeps it in that list).
typedef BOOL (*tWatchCallback)(ObjID objID);
// Called with the object and the rooms it leaves and enters.
typedef void (*tPortalCallback)(ObjID objID, cRoom *roomFrom, cRoom *roomTo);

// Watch 0 is every object (cRooms' constructor).
const int kAllObjWatchHandle = 0;

#endif
