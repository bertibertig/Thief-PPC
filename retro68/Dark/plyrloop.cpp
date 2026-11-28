// Thief PPC: src\sim\plyrloop.cpp (Dromed.exe module plyrloop.obj), the
// player object and its loop client: the player made from the player
// factory (plyrloop.h), its camera, and each frame the camera following
// the player, then the player's mode and movement (footsteps, landing).
//
// Not reconstructed yet: moving the factory's contents to the player
// (IContainSys), the player commands (move_game_cam), PlayerModeUpdate,
// the moving terrain, and the database message's load and save parts
// (the player mode block, the player object's ID). The sim start does not
// put the player where DromEd's editor camera is (vm_spotlight_loc,
// persistent_player_pos): the port has no editor.

#include "loopids.h"
#include "plyrloop.h"

#include "appagg.h"
#include "dbasemsg.h"
#include "iobjsys.h"
#include "linkman.h"
#include "loopapi.h"
#include "loopmsg.h"
#include "objloop.h"
#include "phmod.h"
#include "physapi.h"
#include "playrobj.h"
#include "PortDebug.h"
#include "relation.h"
#include "simman.h"
#include "simtime.h"
#include "UnportedGame.h"
#include "UnportedMission.h"

DEFINE_LG_GUID(LOOPID_Player, 0x32A);

ObjID gPlayerObj;         // Dromed.exe 0x007BC2B8
Camera *gPlayerCam;       // Dromed.exe 0x007BC2BC
// Dromed.exe 0x007BC2C0, 0x007BC2C4, 0x006ACBD8
static tPlayerCreateHook s_PlayerCreateHook;
static IRelation *s_pPlayerFactoryRel;
static ObjID NoPlayerFactory(void);
static tPlayerFactoryHook s_PlayerFactory = NoPlayerFactory;

// Dromed.exe 0x00418610: the default factory (none).
static ObjID NoPlayerFactory(void)
{
    return OBJ_NULL;
}

// Dromed.exe 0x00438CB0
void HookPlayerCreate(tPlayerCreateHook hook)
{
    s_PlayerCreateHook = hook;
}

// Dromed.exe 0x00438CC0
const char *PlayerObjName(void)
{
    return "Player";
}

// Dromed.exe 0x00438CD0
void HookPlayerFactory(tPlayerFactoryHook hook)
{
    s_PlayerFactory = hook != NULL ? hook : NoPlayerFactory;
}

// Dromed.exe 0x00438CF0
void PlayerDestroy(void)
{
    IObjectSystem *objSys;

    if (gPlayerObj != OBJ_NULL) {
        if (s_PlayerCreateHook != NULL)
            s_PlayerCreateHook(kPlayerDestroy, gPlayerObj);
        objSys = AppGetObj(IObjectSystem);
        if (objSys->Exists(gPlayerObj))
            objSys->Destroy(gPlayerObj);
        gPlayerObj = OBJ_NULL;
        SafeRelease(objSys);
    }
    if (gPlayerCam != NULL)
        CameraDetach(gPlayerCam);
}

// Dromed.exe 0x00438E90: the camera on the player.
static void PlayerAttachCamera(void)
{
    if (gPlayerObj != OBJ_NULL) {
        CameraAttach(gPlayerCam, gPlayerObj);
        CameraUpdate(gPlayerCam);
    }
}

// Dromed.exe 0x00438D60: an object of the factory link's archetype (the
// root archetype without one), the factory's clone at its position.
// Port: before it, the stand-in builds the renderer's objects, the
// creatures and the models from the object system (after the difficulty's
// preparation removed objects) and puts the camera at the start marker,
// where its frame places the player (UnportedGame.cpp).
void PlayerCreate(void)
{
    IObjectSystem *objSys, *objSys2;
    ObjID factory, archetype = ROOT_ARCHETYPE;
    LinkID link;
    sLink linkData;
    Position *pos;

    StandInPlayerCreate();
    PlayerDestroy();
    objSys = AppGetObj(IObjectSystem);
    factory = s_PlayerFactory();
    if (factory != OBJ_NULL && (link = s_pPlayerFactoryRel->GetSingleLink(factory, LINKOBJ_WILDCARD)) != LINKID_NULL) {
        s_pPlayerFactoryRel->Get(link, &linkData);
        archetype = linkData.dest;
    }
    gPlayerObj = objSys->BeginCreate(archetype, kObjectConcrete);
    PlayerAttachCamera();
    objSys->NameObject(gPlayerObj, PlayerObjName());
    if (s_PlayerCreateHook != NULL)
        s_PlayerCreateHook(kPlayerCreate, gPlayerObj);
    if (factory != OBJ_NULL) {
        objSys2 = AppGetObj(IObjectSystem);
        objSys2->CloneObject(gPlayerObj, factory);
        // IContainSys: the factory's contents go to the player.
        if ((pos = ObjPosGet(factory)) != NULL)
            ObjPosCopyUpdate(gPlayerObj, pos);
        SafeRelease(objSys2);
    }
    objSys->EndCreate(gPlayerObj);
    SafeRelease(objSys);
    ThiefLogAlways("player: object %d from archetype %d at factory %d", gPlayerObj, archetype, factory);
}

// Dromed.exe 0x00438EC0
Position *PlayerPosition(void)
{
    ObjID factory;

    if (gPlayerObj != OBJ_NULL)
        return ObjPosGet(gPlayerObj);
    if ((factory = s_PlayerFactory()) != OBJ_NULL)
        return ObjPosGet(factory);
    return NULL;
}

// Dromed.exe 0x00438FA0: on the sim's start (and resume) the player is
// made if there is none, and the camera goes on it. (DromEd then puts it
// where the editor's camera is, see above.)
static void PlayerSimListener(const sDispatchMsg *msg, const sDispatchListenerDesc *)
{
    if (msg->kind != kSimInit && msg->kind != kSimResume)
        return;
    // kSimInit: ResetMovingTerrain()
    if (gPlayerObj == OBJ_NULL)
        PlayerCreate();
    PlayerAttachCamera();
}

// 0x006ACC00: start and resume.
static const sDispatchListenerDesc kPlayerSimListenerDesc = { &LOOPID_Player, kSimInit | kSimResume,
                                                              PlayerSimListener, NULL };

// Dromed.exe 0x00439220
static void PlayerListenToSim(void)
{
    ISimManager *simMan = AppGetObj(ISimManager);

    simMan->Listen(&kPlayerSimListenerDesc);
    SafeRelease(simMan);
}

// Dromed.exe 0x00439200
static void PlayerUnlistenToSim(void)
{
    ISimManager *simMan = AppGetObj(ISimManager);

    simMan->Unlisten(&LOOPID_Player);
    SafeRelease(simMan);
}

// Dromed.exe 0x004391B0: the player's camera, at the origin.
static void PlayerCameraInit(void)
{
    mxs_vector pos = { 0, 0, 0 };
    mxs_angvec ang = { 0, 0, 0 };

    if (gPlayerCam == NULL)
        gPlayerCam = CameraInit(&pos, &ang, OBJ_NULL);
}

// Dromed.exe 0x004390A0 (create_factory_rel): no data, no query cases.
static void PlayerCreateFactoryRelation(void)
{
    static const sRelationDesc desc = { "PlayerFactory", 0, 0, 0 };
    static const sRelationDataDesc ddesc = LINK_NO_DATA;

    s_pPlayerFactoryRel = CreateStandardRelation(&desc, &ddesc, 0);
}

// Dromed.exe 0x00439250 (reset and post load; see above): after a load
// without a player, an object still named "Player" is renamed, and the
// camera goes to the factory.
static void PlayerDatabaseMsg(const sDatabaseMsg *msg)
{
    IObjectSystem *objSys;
    ObjID old;
    Position *pos;

    switch (DB_MSG(msg->msg)) {
    case kDatabaseReset:
        PlayerMovementReset();
        PlayerModeReset();
        PlayerDestroy();
        break;
    case kDatabasePostLoad:
        if (gPlayerObj != OBJ_NULL)
            break;
        if (msg->msg & kObjPartConcrete) {
            objSys = AppGetObj(IObjectSystem);
            if ((old = objSys->GetObjectNamed(PlayerObjName())) != OBJ_NULL)
                objSys->NameObject(old, "OldPlayer");
            SafeRelease(objSys);
        }
        if ((pos = PlayerPosition()) != NULL) {
            PlayerCameraInit();
            CameraSetLocation(gPlayerCam, &pos->loc.vec, &pos->fac);
        }
        // PostLoadMovingTerrain()
        break;
    }
}

// Dromed.exe 0x004390F0
static eLoopMessageResult PlayerReceiveMessage(void *context, eLoopMessage message, tLoopMessageData data)
{
    switch (message) {
    case kMsgNormalFrame:
    case kMsgPauseFrame:
        CameraUpdate(gPlayerCam);
        // Port: the test hooks' places and the free camera (PortDebug.h),
        // and the renderer's camera from the player's.
        UnportedCameraFrame();
        // PlayerModeUpdate()
        // Port: not while the camera flies.
        if (IsSimTimePassing() && !PortDebugFly())
            PlayerMovementUpdate();
        break;
    case kMsgEnd:
        delete (tLoopClientData *)context;
        break;
    case kMsgDatabase:
        PlayerDatabaseMsg((const sDatabaseMsg *)data);
        break;
    case kMsgAppInit:
        PlayerListenToSim();
        PlayerCameraInit();
        // register_player_commands()
        PlayerCreateFactoryRelation();
        // PlayerMovementInit(), PlayerModeInit()
        break;
    case kMsgAppTerm:
        PlayerUnlistenToSim();
        // PlayerMovementTerm(), PlayerModeTerm()
        break;
    }
    return kLoopDispatchContinue;
}

// Dromed.exe 0x004390C0
static ILoopClient *PlayerClientFactory(const sLoopClientDesc *desc, tLoopClientData data)
{
    tLoopClientData *context = new tLoopClientData;

    *context = data;
    return CreateSimpleLoopClient(PlayerReceiveMessage, context, desc);
}

// Dromed.exe 0x006ACC70
const sLoopClientDesc PlayerLoopClientDesc = {
    &LOOPID_Player,
    "Player Object Client",
    0x4000,
    kMsgEnd | kMsgsFrame | kMsgDatabase | kMsgAppInit | kMsgAppTerm,
    kLCF_Callback,
    { PlayerClientFactory },
    { 0, 0, 0, 0 },
    {
        { { kConstrainBefore, &LOOPID_Biped }, kMsgNormalFrame | kMsgPauseFrame },
        { { kConstrainAfter, &LOOPID_ObjSys }, kMsgDatabase },
        { { kConstrainBefore, &LOOPID_SimLoop }, kMsgNormalFrame | kMsgPauseFrame },
    }
};
