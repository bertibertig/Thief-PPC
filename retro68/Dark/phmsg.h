// Thief PPC: src\physics\phmsg.h, phscrt.h (Dromed.exe modules phmsg.obj
// and subscrip.obj): the physics' messages to the scripts and the
// subscriptions they go by.
//
// A script subscribes its object to kinds of messages (the physics script
// service, phscrpt.cpp: SubscribeMsg, UnsubscribeMsg); the physics sends
// collisions, contacts made and broken, entering and leaving an edge
// trigger, falling asleep and waking up (sPhysMsg, phscrpt.h) only to
// subscribed objects. 1.37's subscribe service (cSubscribeService, made
// with 3 bits in PhysInit, Dromed.exe 0x0052967C) counts per object and
// bit; IsSubscribed checks only the first three bits, so an object with
// any subscription also gets FellAsleep and WokeUp.
#ifndef PHMSG_H
#define PHMSG_H

#include "objtype.h"
#include "matrixs.h"

// ePhysScriptMsgType (phscrt.h)
#define kNoMsg 0x0000
#define kCollisionMsg 0x0001
#define kContactMsg 0x0002
#define kEnterExitMsg 0x0004
#define kFellAsleepMsg 0x0008
#define kWokeUpMsg 0x0010
#define kMadePhysMsg 0x0100
#define kMadeNonPhysMsg 0x0200

// ePhysCollisionType
#define kCollNone 0x0000
#define kCollTerrain 0x0001
#define kCollObject 0x0002

// ePhysContactType
#define kContactNone 0x0000
#define kContactFace 0x0001
#define kContactEdge 0x0002
#define kContactVertex 0x0004
#define kContactSphere 0x0008
#define kContactSphereHat 0x0010
#define kContactOBB 0x0020

// ePhysContact, ePhysEnterExit
// (enums: sRoomMsg has its own kEnter, kExit.)
enum ePhysContact { kContactCreate, kContactDestroy };
enum ePhysEnterExit { kEnter, kExit };

// ePhysMessageResult: a script's reply.
#define kPM_StatusQuo 0
#define kPM_Nothing 1
#define kPM_Bounce 2
#define kPM_Slay 3
#define kPM_NonPhys 4

// cSubscribeService (Dromed.exe subscrip.obj) as pPhysSubscribeService.
void PhysSubscribe(ObjID obj, int bits);
void PhysUnsubscribe(ObjID obj, int bits);
int PhysIsSubscribed(ObjID obj, int bits);
void PhysSubscriptionsReset(void);
// cSubscribeService::Read (Dromed.exe 0x004558A0): the PHYS_SYSTEM block's
// last part.
typedef void (*PhysMsgReadFunc)(void *buffer, unsigned size, unsigned count);
void PhysSubscriptionsRead(PhysMsgReadFunc read);
// Port: how many objects are subscribed (the physics' fast way out).
int PhysNumSubscriptions(void);

// phmsg.cpp: sent at once to the object's scripts.
void PhysMessageFellAsleep(ObjID obj);
void PhysMessageWokeUp(ObjID obj);
void PhysMessageMadePhysical(ObjID obj);
void PhysMessageMadeNonPhysical(ObjID obj);
// A collision of obj's submodel with the terrain (collObj OBJ_NULL: the
// port has no texture objects) or another object's submodel (type
// kCollObject; that object gets it too, with the normal reversed). The
// replies (kPM_*) of both.
void PhysMessageCollision(ObjID obj, int submod, int type, ObjID collObj, int collSubmod, const mxs_vector &normal,
                          float magnitude, const mxs_vector &pt, int *reply1, int *reply2);
void PhysMessageContactCreate(ObjID obj, int submod, int type, ObjID contactObj, int contactSubmod);
void PhysMessageContactDestroy(ObjID obj, int submod, int type, ObjID contactObj, int contactSubmod);
// An edge trigger (obj) entered or left by transObj's submodel.
void PhysMessageEnter(ObjID obj, ObjID transObj, int transSubmod);
void PhysMessageExit(ObjID obj, ObjID transObj, int transSubmod);

#endif
