// Thief PPC: src\sim\roomsys.h: the room system's entry points
// (roomcore.cpp), called by its loop client (roomloop.cpp).
#ifndef ROOMSYS_H
#define ROOMSYS_H

#include "roombase.h"

void InitRooms(void);                     // Dromed.exe 0x004D0360
void TermRooms(void);                     // Dromed.exe 0x004D0410
void ClearRooms(void);                    // Dromed.exe 0x004D0460
void LoadRooms(RoomReadWrite movefunc);   // Dromed.exe 0x004D0480
void SaveRooms(RoomReadWrite movefunc);   // Dromed.exe 0x004D0760
// After a load: every object with a position is put in its room.
void PostLoadRooms(void);                 // Dromed.exe 0x004D04C0
// At the sim's start: the same, with the room messages for each object
// that is in a room (from room object 0).
void InitObjRooms(void);                  // Dromed.exe 0x004D0640

// TRUE once a room database has been loaded (Dromed.exe 0x007DC4F0).
extern BOOL g_RoomsOK;

#endif
