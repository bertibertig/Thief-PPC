// Thief PPC: src\sim\plyrloop.h: the player object and its camera
// (plyrloop.cpp). The player is made from the player factory, the object
// with the PlayerFactory link (the start marker): an object of the link's
// archetype, named "Player", a clone of the factory at its position.
#ifndef PLYRLOOP_H
#define PLYRLOOP_H

#include "camera.h"
#include "objpos.h"

// What the player create hook hears (HookPlayerCreate).
enum ePlayerCreateMsg {
    kPlayerCreate = 0,
    kPlayerDestroy = 1,
    kPlayerLoad = 2
};
typedef void (*tPlayerCreateHook)(int msg, ObjID player);
// The object the player is made from (OBJ_NULL: none).
typedef ObjID (*tPlayerFactoryHook)(void);

extern Camera *gPlayerCam;                    // Dromed.exe 0x007BC2BC

void HookPlayerCreate(tPlayerCreateHook hook);       // Dromed.exe 0x00438CB0
const char *PlayerObjName(void);                     // Dromed.exe 0x00438CC0
void HookPlayerFactory(tPlayerFactoryHook hook);     // Dromed.exe 0x00438CD0
void PlayerDestroy(void);                            // Dromed.exe 0x00438CF0
void PlayerCreate(void);                             // Dromed.exe 0x00438D60
// The player's position, or the factory's before there is a player.
Position *PlayerPosition(void);                      // Dromed.exe 0x00438EC0

#endif
