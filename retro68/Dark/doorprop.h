// Thief PPC: src\doorprop.h: the door properties "RotDoor" (a door that
// turns about one of its axes) and "TransDoor" (one that slides along
// one), their values and the door physics' access to them
// (doorprop.cpp; the motion: doorphys.cpp).
//
// The values as 1.37 keeps and saves them (packed, little-endian; the
// port reads and writes them field by field): type +0x00, closed +0x04
// and open +0x08 (degrees about the axis, or the distance along it),
// base_speed +0x0C (rad/s, units/s), axis +0x10, status +0x14,
// hard_limits +0x18, sound_blocking +0x1C (float, percent), vision_blocking
// +0x20, push_mass +0x24 (version 1000 on, else 25), base_closed_location
// +0x28, base_open_location +0x34, base_location +0x40, base_angle +0x4C
// (6 bytes), base +0x52, room1 +0x56, room2 +0x5A: 94 bytes, TransDoor's
// whole value (version 1000). RotDoor adds clockwise +0x5E and (version
// 1001) base_closed_facing +0x62 and base_open_facing +0x68: 110 bytes.
#ifndef DOORPROP_H
#define DOORPROP_H

#include "matrixs.h"
#include "objtype.h"

enum eDoorType { kDoorRot = 0, kDoorTrans = 1 };

// sDoorProp's status (doorphys.h DOOR_*).
enum eDoorStatus {
    kDoorClosed = 0,
    kDoorOpen = 1,
    kDoorClosing = 2,
    kDoorOpening = 3,
    kDoorHalt = 4,
    kDoorNoDoor = 5
};

struct sDoorProp {
    int type;                          // eDoorType
    float closed, open;
    float base_speed;
    int axis;
    int status;                        // eDoorStatus
    int hard_limits;
    float sound_blocking;
    int vision_blocking;
    float push_mass;
    mxs_vector base_closed_location;
    mxs_vector base_open_location;
    mxs_vector base_location;
    mxs_angvec base_angle;
    float base;
    int room1, room2;
    // RotDoor only.
    int clockwise;
    mxs_angvec base_closed_facing;
    mxs_angvec base_open_facing;
};

// Dromed.exe 0x004B7BF0, 0x004B8320 (RotDoorPropertyInit,
// TransDoorPropertyInit; EngineFeaturesInit), and their terms.
void RotDoorPropertyInit(void);
void TransDoorPropertyInit(void);
void RotDoorPropertyTerm(void);
void TransDoorPropertyTerm(void);

// Dromed.exe 0x004B7A60: the object's RotDoor value, else its TransDoor
// value, NULL when it has neither.
sDoorProp *GetDoorProperty(ObjID obj);
int ObjHasRotDoor(ObjID obj);
int ObjHasTransDoor(ObjID obj);
// The property's Set with the door's value (in place: its listener runs;
// rot doors set with rot_door_lock, which the listener ignores).
void DoorPropSet(ObjID obj, sDoorProp *prop, int locked);

#endif
