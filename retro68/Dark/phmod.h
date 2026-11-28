// Thief PPC: the physics model (src\physics phmod.h, phmodsph.h, phmodobb.h,
// phmods.h, phdyn.h, phctrl.h, phcontct.h, phclsn.h, phref.h, physapi.h),
// the part the player needs: one sphere model with the player's five
// submodels, its dynamics, velocity controls, terrain and object contacts
// and constraints, and the collisions of a frame; and the other objects'
// models as the mission's PHYS_SYSTEM block saved them (sPhysObjModel),
// which the player collides with. Doors move on their velocity controls
// and limits (doorphys.cpp); a sphere or point model that wakes up (a
// velocity, a push, a launch) is simulated like the player's on a
// sPhysModel of its own (sPhysObjModel::dyn, phcore.cpp) until it falls
// asleep again. The classes of the original are plain structs here.
#ifndef PHMOD_H
#define PHMOD_H

#include "objpos.h"
#include "wrdb.h"

// physapi.h: the player's submodels in the original's order.
#define PLAYER_HEAD 0
#define PLAYER_FOOT 1
#define PLAYER_BODY 2
#define PLAYER_KNEE 3
#define PLAYER_SHIN 4
#define PLAYER_RADIUS 1.2f
#define PLAYER_HEIGHT 6.0f
#define PLAYER_HEAD_POS ((PLAYER_HEIGHT / 2) - PLAYER_RADIUS)
#define PLAYER_FOOT_POS (-(PLAYER_HEIGHT / 2))
#define PLAYER_BODY_POS ((PLAYER_HEIGHT / 2) - (PLAYER_RADIUS * 3))
#define PLAYER_KNEE_POS (-(PLAYER_HEIGHT * (13.0f / 30.0f)))
#define PLAYER_SHIN_POS (-(PLAYER_HEIGHT * (11.0f / 30.0f)))
#define DEFAULT_SPRING_TENSION 0.6f
#define DEFAULT_SPRING_DAMPING 0.02f

#define PHYS_MAX_SUBMODELS 5
#define PHYS_MAX_OBJ_SUBMODELS 8   // ropes: eight points; OBBs: six faces
#define PHYS_MAX_CONTACTS 8
#define PHYS_MAX_EDGES 32
#define PHYS_MAX_CONSTRAINTS 32

// phconst.h
extern const mxs_vector kGravityDir;
#define kGravityAmt 32.0f
#define kFrictionFactor 0.03f
#define kBreakTerrainContactDist 0.1f
#define kBreakTerrainContactVel 5.0f
#define kTerrainBounce 0.1f
#define kMaxFrameCollisions 32
#define kBreakObjectContactVel 5.0f
#define kBreakAllObjectContactVel 1000.0f
#define kBreakObjectContactDist 0.2f
#define kSphereVsOBBEpsilon 0.001f

// The submodel types as the files save them.
enum ePhysModelType {
    kPMT_Sphere = 0,
    kPMT_BSP = 1,
    kPMT_Point = 2,
    kPMT_OBB = 3,
    kPMT_SphereHat = 4
};

// cPhysModel's flags (kPMF_*).
#define kPMF_Sleeping 0x40
#define kPMF_NonMoveable 0x200
#define kPMF_Player 0x800
#define kPMF_Creature 0x1000
#define kPMF_Rope 0x4000
#define kPMF_RemovesOnSleep 0x2000
#define kPMF_PressurePlate 0x8000
#define kPMF_Weapon 0x10000
#define kPMF_FacesVel 0x40000
#define kPMF_MovingTerrain 0x100000
#define kPMF_Door 0x200000
#define kPMF_AICollides 0x400000

// cPhysCtrlData's type (kPCT_*).
#define kPCT_VelControl 1
#define kPCT_RotVelControl 2
#define kPCT_LocControl 4
#define kPCT_RotControl 8

// cPhysModel's limits (phmod.cpp AddAngleLimit, AddTransLimit): a plane
// the model's rotation or location must not cross; the callback (a
// door's, doorphys.cpp) decides what happens there and returns TRUE when
// the model stops.
typedef int (*PhysLimitCallback)(ObjID obj);

#define PHYS_MAX_LIMITS 2

struct sPhysAngleLimit {
    int axis;                  // the facing's axis it turns about
    int ref;                   // the facing's axis checked against the plane
    mxs_vector normal;         // the plane through the axis
    PhysLimitCallback callback;
};

struct sPhysTransLimit {
    mxs_vector normal;         // towards the side the model is on
    float d;                   // normal·p = d on the plane
    PhysLimitCallback callback;
};

// A model other than the player's (cPhysModel with cPhysSphereModel or
// cPhysOBBModel), as PHYS_SYSTEM saved it (re/formats/physsys.md): the
// fields the player's collisions use. An OBB's six submodels are its
// faces (+x +y +z, -x -y -z of its facing); the others' are spheres
// (radius > 0) or points.
struct sPhysModel;

struct sPhysObjModel {
    ObjID obj;
    ulong flags;               // kPMF_*
    int numSubModels;
    ePhysModelType type[PHYS_MAX_OBJ_SUBMODELS];
    float radius[PHYS_MAX_OBJ_SUBMODELS];       // spheres and points
    mxs_vector subLoc[PHYS_MAX_OBJ_SUBMODELS];  // the submodels' locations
    Position pos;              // the model's location and facing
    mxs_vector obbOffset;      // OBB: the box's centre from the location
    mxs_vector edgeLen;        // OBB: the box's size along its axes
    int edgeTrigger;           // OBB: only reports entering and leaving
    int climbableSides;        // OBB: bit per face
    mxs_vector velocity;       // its cPhysDynData
    float mass, elasticity, density;
    float gravity;             // m_gravity: the share of kGravityAmt (PhysAttr's gravity / 100)
    float baseFriction;
    int rotAxes, restAxes;     // ePhysAxes bits (rest: +x +y +z -x -y -z)
    ulong ctrlType;            // its cPhysCtrlData's kPCT_* bits
    int active;                // on the moving or stationary list
    mxs_vector cog;            // centre of gravity: the model turns about location - facing·cog
    // The controls a door moves by (cPhysCtrlData): velocity in the
    // world (kPCT_VelControl), rotational velocity in the world in rad/s
    // (kPCT_RotVelControl); and its limits.
    mxs_vector ctrlVelocity;
    mxs_vector ctrlRotVelocity;
    int numAngleLimits, numTransLimits;
    sPhysAngleLimit angleLimits[PHYS_MAX_LIMITS];
    sPhysTransLimit transLimits[PHYS_MAX_LIMITS];
    int moving;                // port: on phcore.cpp's list of moving models
    // Port: a sphere or point model's simulation while it is awake
    // (phcore.cpp PhysWakeObjModel; kept while it sleeps, for its
    // contacts and constraints), and whether it is on the awake list.
    struct sPhysModel *dyn;
    int awake;
    // Port: the broad phase's mark (phcore.cpp CheckModelObjectCollisions),
    // the box the ref system filed it by and an OBB's faces (normals and
    // plane constants), kept while the model does not move (phref.cpp
    // PhysRefSystemRebuild).
    ulong seen;
    mxs_vector bmin, bmax;
    int *refCells;             // the cells it is filed in (phref.cpp)
    int numRefCells;
    int obbCached;
    mxs_vector obbNormals[6];
    float obbConstants[6];
};

// cFacePoly: a polygon's plane and the planes through its edges (normals
// outwards, so a point over the polygon has normal·p − d <= 0 for all).
struct sPhysFacePlane {
    mxs_vector normal;
    float d;
};

struct sPhysFaceContact {
    short cell, poly;
    sPhysFacePlane plane;      // normal·p + d = 0 (the world rep's form)
    int numEdges;
    sPhysFacePlane edges[PHYS_MAX_EDGES];
};

struct sPhysEdgeContact {
    mxs_vector start, end;
};

struct sPhysVertexContact {
    mxs_vector point;
};

// cPhysSubModelInst of an object contact (phcontct.cpp): a submodel of
// another model (an OBB's: the face).
struct sPhysObjContact {
    sPhysObjModel *model;
    int subModId;
};

// A location with the end and target of the frame's movement
// (cPhysPosition: m_position, m_targetposition, m_endposition).
struct sPhysPos {
    Location loc;
    Location target;
    Location end;
};

struct sPhysSubModel {
    ePhysModelType type;
    float radius;
    mxs_vector offset;         // from the model, before its heading
    sPhysPos pos;
    mxs_vector velocity;       // its cPhysDynData
    float springTension, springDamping;
    int numFace, numEdge, numVertex;
    sPhysFaceContact face[PHYS_MAX_CONTACTS];
    sPhysEdgeContact edge[PHYS_MAX_CONTACTS];
    sPhysVertexContact vertex[PHYS_MAX_CONTACTS];
    int numObj;
    sPhysObjContact obj[PHYS_MAX_CONTACTS];
    int numConstraints;
    mxs_vector constraints[PHYS_MAX_CONSTRAINTS];
};

// cPhysCtrlData: velocity control along the facing's axes.
struct sPhysCtrl {
    int velControlled;
    int axis[3];
    float speed[3];
    mxs_vector velocity;
    float velocityRate;
};

struct sPhysModel {
    // Port: the model's object and, for an object's simulation, its
    // saved model (NULL: the player's model).
    ObjID obj;
    sPhysObjModel *objModel;
    float gravity;             // m_gravity (1 for the player)
    int allowedToSleep;        // cPhysModel::AllowedToSleep: no moving object under it
    int atRest;                // cPhysModel::AtRest
    sPhysPos pos;
    float heading;             // degrees, the model's facing (tz)
    float headPitch;           // degrees, the head submodel's (ty)
    mxs_vector velocity, acceleration;
    float mass, elasticity, density, baseFriction;
    float currentTime;
    int frozen, collisionCount;
    sPhysCtrl ctrl;
    int numConstraints;
    mxs_vector constraints[PHYS_MAX_CONSTRAINTS];
    int numSubModels;
    sPhysSubModel sub[PHYS_MAX_SUBMODELS];
    // Climbing and mantling (cPhysModel m_climbingObj, m_ropeSegment,
    // m_ropePct, m_mantlingState, m_mantlingTargVec; phclimb.cpp): the
    // object climbed (an OBB with climbable sides or a rope, OBJ_NULL:
    // none), on a rope the segment (the point below, 1..7; -1: none) and
    // how far up it the model is (0 at the point below, 1 at the one
    // above); the mantle's state (1..4 mantling, 5 done) and its target.
    ObjID climbingObj;
    int ropeSegment;
    float ropePct;
    int mantlingState;
    mxs_vector mantlingTarget;
};

enum ePhysClsnType {
    kPC_StationaryObject = 0x01,
    kPC_MoveableObject = 0x02,
    kPC_OBBObject = 0x04,
    kPC_SphereHatObject = 0x08,
    kPC_Object = 0x0F,
    kPC_TerrainFace = 0x10,
    kPC_TerrainEdge = 0x20,
    kPC_TerrainVertex = 0x40,
    kPC_Terrain = 0x70
};

// cPhysClsn: the player's submodel against the terrain or an object's
// submodel (model2, subModId2: an OBB's face, -(face + 1) when the
// submodel leaves an edge trigger).
struct sPhysClsn {
    ePhysClsnType type;
    float t0, dt;              // happens at t0 + dt in the frame
    mxs_vector clsnPt;         // where it touches
    int subModId;
    mxs_vector loc;            // the submodel's centre then
    short cell, poly;          // the polygon (faces; edges and vertices: one of theirs)
    mxs_vector edgeStart, edgeEnd, vertex;
    mxs_vector normal;
    sPhysObjModel *model2;
    int subModId2;
    mxs_vector loc2;           // model2's location then
};

// The player's model, NULL before PhysCreateDefaultPlayer.
extern sPhysModel *g_pPlayerModel;

// phutils.cpp
void PhysRemNormComp(mxs_vector *vec, const mxs_vector *normList, int size);
void PhysRemNormComp(mxs_vector *vec, const mxs_vector &norm);
void PhysRemNormComp(mxs_vector *vec, const mxs_vector &norm1, const mxs_vector &norm2);
int PhysSolveLnPtDist(const mxs_vector &p1, const mxs_vector &v1, const mxs_vector &p2, float r, float dt, float *t);
int PhysSolveLnPtDistVec(const mxs_vector &p1, const mxs_vector &delta, const mxs_vector &p2, float r, float dt,
                         float *t);

// phcontct.cpp
void PhysMakeFaceContact(sPhysFaceContact *contact, int cell, int poly);
// cFaceContact(cPhysOBBModel *, int side): the face's plane as
// normal·p + d = 0 and its four edge planes.
void PhysMakeOBBFaceContact(sPhysFaceContact *contact, const sPhysObjModel *model, int side);
void PhysCreateObjectContact(sPhysModel *model, int subModId, sPhysObjModel *model2, int subModId2);
void PhysDestroyObjectContact(sPhysModel *model, int subModId, int index);
void PhysDestroyAllObjectContacts(sPhysModel *model, int subModId);
int PhysInObjectContact(const sPhysModel *model);
mxs_vector PhysEdgeNormal(const sPhysEdgeContact *edge, const mxs_vector &pt);
float PhysEdgeDist(const sPhysEdgeContact *edge, const mxs_vector &pt);
mxs_vector PhysVertexNormal(const sPhysVertexContact *vertex, const mxs_vector &pt);

// phmod.cpp
void PhysSetLocation(Location *loc, const mxs_vector &vec);
void PhysClearConstraints(sPhysModel *model);
void PhysAddConstraint(sPhysModel *model, int subModId, const mxs_vector &norm);
void PhysAddConstraint(sPhysModel *model, const mxs_vector &norm);
void PhysApplyConstraints(sPhysModel *model, mxs_vector *vec);
void PhysApplyConstraints(sPhysModel *model, int subModId, mxs_vector *vec);
void PhysUpdateModel(sPhysModel *model, float dt);
int PhysCreateFaceContact(sPhysModel *model, int subModId, int cell, int poly);
void PhysCreateEdgeContact(sPhysModel *model, int subModId, const mxs_vector &start, const mxs_vector &end);
void PhysCreateVertexContact(sPhysModel *model, int subModId, const mxs_vector &point);
void PhysDestroyFaceContact(sPhysModel *model, int subModId, int index);
void PhysDestroyAllTerrainContacts(sPhysModel *model, int subModId);
int PhysInTerrainContact(const sPhysModel *model);

// phmod.cpp: climbing and mantling's parts of cPhysModel.
// SetTargetLocation (Dromed.exe 0x00518360): the model's target there
// and its end with it, the submodels' targets, springs and ends anew (as
// in a 0.1 s frame).
void PhysSetTargetLocation(sPhysModel *model, const mxs_vector &target);
// UpdateEndLocation(int, float) (0x00517D10): one submodel's end from
// its velocity.
void PhysUpdateSubModEndLocation(sPhysModel *model, int subModId, float dt);
// IsRopeClimbing (0x00519930): climbing an object whose model is a rope.
int PhysIsRopeClimbing(const sPhysModel *model);
// ComputeRopeSegPct (0x00518610): after the move, the rope segment the
// model is on and how far up it.
void PhysComputeRopeSegPct(sPhysModel *model);

// phmod.cpp: cPhysModel(PhysReadWrite) into a model; FALSE when the
// read went wrong (a bad submodel count).
typedef void (*PhysReadFunc)(void *buffer, unsigned size, unsigned count);
extern int g_PhysVersion;
int PhysReadObjModel(sPhysObjModel *model, PhysReadFunc read);

// phmodsph.cpp
void PhysReadSphereModel(sPhysObjModel *model, PhysReadFunc read);
int PhysCheckTerrainCollision(sPhysModel *model, int subModId, float t0, float dt, sPhysClsn *clsn);
float PhysTerrainDistance(const sPhysModel *model, int subModId, const sPhysFaceContact *face);

// phmodobb.cpp (cPhysOBBModel)
void PhysReadOBBModel(sPhysObjModel *model, PhysReadFunc read);
void PhysOBBGetNormals(const sPhysObjModel *model, mxs_vector normals[6]);
void PhysOBBGetConstants(const sPhysObjModel *model, const mxs_vector normals[6], float constants[6]);
void PhysOBBGetNormal(const sPhysObjModel *model, int side, mxs_vector *normal);
void PhysAngToMat(const mxs_angvec *ang, mxs_vector m[3]);
// mx_mat2ang (Dromed.exe 0x005D3C50): the facing of a rotation's columns.
void PhysMatToAng(const mxs_vector m[3], mxs_angvec *ang);
// Port: the faces kept (obbCached) until the model moves.
void PhysOBBCacheFaces(sPhysObjModel *model);

// phmods.cpp (cPhysModels): the objects' models.
extern sPhysObjModel *g_aPhysObjModels;
extern int g_nPhysObjModels;
void PhysModelsRead(PhysReadFunc read);
void PhysModelsDestroyAll(void);
sPhysObjModel *PhysModelsGet(ObjID obj);

// phref.cpp: the objects' models by cell (the physics' ref system).
void PhysRefSystemClear(void);
void PhysRefSystemRebuild(void);
// A model that moved (or became active) filed again by its box's cells;
// its box and face cache with it.
void PhysRefUpdate(sPhysObjModel *model);
// The objects' models with refs in the cell: *list, count returned.
int PhysRefsInCell(int cell, sPhysObjModel *const **list);
// The cells a box reaches from the seed's cell (PortalCellsInArea).
int PhysRefCellsOfBox(const mxs_vector &bmin, const mxs_vector &bmax, Location *seed, int *cells, int max);

// phmodutl.cpp
float PhysGetObjsNorm(const sPhysModel *model, int subModId, const sPhysObjModel *model2, int subModId2,
                      mxs_vector *normal);

// collprop.cpp, collide.cpp (P$CollisionType)
#define COLLISION_NONE 0
#define COLLISION_BOUNCE 0x01
#define COLLISION_KILL 0x02
#define COLLISION_SLAY 0x04
#define COLLISION_NO_SOUND 0x08
#define COLLISION_NORESULT 0x10
#define COLLISION_FULL_SOUND 0x20
#define CF_US_SHF 0
#define CF_THEM_SHF 16
void CollisionTypePropInit(void);
void CollisionTypePropTerm(void);
int ObjGetCollisionType(ObjID obj, int *type);
int CollideTest(ObjID obj1, ObjID obj2);

// phprop.cpp
void InitPhysicsProperties(void);
void TermPhysicsProperties(void);

// phctrl.cpp
void PhysCtrlSetVelocity(sPhysModel *model, int axis, float speed, float rate);
void PhysCtrlStopVelocity(sPhysModel *model, int axis);
void PhysCtrlControlVelocity(sPhysModel *model);

// phmod.cpp: the limits (cPhysModel::AddAngleLimit, AddTransLimit) and
// the control flags a door changes (cPhysCtrlData).
void PhysClearAngleLimits(sPhysObjModel *model);
void PhysClearTransLimits(sPhysObjModel *model);
void PhysAddAngleLimit(sPhysObjModel *model, const mxs_angvec *facing, int axis, int degrees,
                       PhysLimitCallback callback);
void PhysAddTransLimit(sPhysObjModel *model, const mxs_vector &limit, PhysLimitCallback callback);
void PhysObjSetRotation(sPhysObjModel *model, const mxs_angvec *fac);
void PhysObjSetLocation(sPhysObjModel *model, const mxs_vector &loc);
void PhysObjControlRotationalVelocity(sPhysObjModel *model, const mxs_vector &rotVel);
void PhysObjControlVelocity(sPhysObjModel *model, const mxs_vector &vel);
void PhysObjStopControl(sPhysObjModel *model);

// phcore.cpp
void PhysUpdate(long dtMsec);
// cPhysModel::SetSleep for an object's model (Dromed.exe 0x00517560):
// awake, a sphere or point model is simulated (its sPhysModel made from
// the saved one on the first wake-up) and goes on the moving list; asleep
// it costs nothing per frame. The messages PhysWokeUp/PhysFellAsleep go
// to subscribed scripts. FALSE when the model cannot wake (an OBB, a
// rope or creature, a location-controlled model: they move only by their
// controls, MoveObjModels).
int PhysSetObjModelSleep(sPhysObjModel *model, int sleep);
// The object's velocity (cPhysDynData::SetVelocity) on its simulation,
// which wakes up; FALSE when the model cannot move by itself.
int PhysSetObjModelVelocity(sPhysObjModel *model, const mxs_vector &velocity);
// At the database's load (PhysUpdateProperties): every model asleep, the
// loose spheres awake for their first frames, as 1.37's moving list after
// a load (they settle and fall asleep).
void PhysInitObjModelSleep(void);
// The model put at loc with the facing, asleep, its simulation made anew
// on the next wake-up (a launch, a teleport).
void PhysPlaceObjModel(sPhysObjModel *model, const mxs_vector &loc, const mxs_angvec *fac);
// Port: the simulations go with the mission's models (PhysModelsDestroyAll).
void PhysFreeObjModelDyn(sPhysObjModel *model);
// The awake models (port: for the debug commands and tests).
int PhysNumAwakeObjModels(void);
// Port: log the object's simulation every frame (and its falling asleep),
// OBJ_NULL: none.
void PhysTraceObj(ObjID obj);
int PhysIsPlayerModel(const sPhysModel *model);
// Port: a model with a velocity control on the list the frame moves
// (TRUE), or off it.
void PhysSetObjModelMoving(sPhysObjModel *model, int moving);
void PhysClearMovingModels(void);
void PhysEmergencyStop(sPhysModel *model, int subModId);

// physapi.cpp
void PhysRead(PhysReadFunc read);
void PhysUpdateProperties(void);
void PhysGetAABBox(const sPhysObjModel *model, mxs_vector *bmin, mxs_vector *bmax);
void PhysGetPlayerAABBox(const sPhysModel *model, mxs_vector *bmin, mxs_vector *bmax);
void PhysCreateDefaultPlayer(const mxs_vector &pos, float heading);
// PhysGetVelocity, PhysSetVelocity (physapi.cpp) by model; the launch of a
// projectile model (launchProjectile's physics part, gunproj.cpp).
int PhysGetObjVelocity(ObjID obj, mxs_vector *velocity);
void PhysDestroyPlayer(void);
int PhysGetFriction(sPhysModel *model, float *friction);
void PhysAxisControlVelocity(int axis, float speed);
void PhysStopAxisControlVelocity(int axis);
int PhysObjOnGround(const sPhysModel *model);
void PhysPlayerJump(float jumpSpeed);

// The model's location tried with delta added (NULL: none):
// PhysObjValidPos (Dromed.exe 0x0052B310) checks that every sphere is in
// the world (SphrSphereInWorld) and every point in a cell; terrain only.
int PhysObjValidPos(const sPhysModel *model, const mxs_vector *delta);
// PhysSetModLocation (0x00529DA0) for the player: the model and its
// submodels put at loc (the submodels at their offsets), the move's
// velocity kept.
void PhysSetModLocation(sPhysModel *model, const mxs_vector &loc);

// phclimb.cpp (Dromed.exe module phclimb.obj): the player climbing OBBs
// with climbable sides and ropes, and mantling onto ledges.
int PhysPlayerIsClimbing(void);
int PhysPlayerIsMantling(void);
int PhysModelIsMantling(const sPhysModel *model);
void BreakClimb(sPhysModel *model, int jumping, int jumpThru);
int CheckClimb(sPhysModel *model);
void BreakMantle(sPhysModel *model);
int CheckMantle(sPhysModel *model);
void UpdateMantling(sPhysModel *model, float dt);
// Port: the rope the player jumped off is not collided with for 1 s
// (1.37's pass-through time of its model).
int PhysObjModelPassThru(const sPhysObjModel *model);
void PhysUpdatePassThru(float dt);
void PhysClearPassThru(void);

// phcore.cpp: ConstrainFromObjects for CheckClimb (the new climbing
// constraints at once).
void PhysConstrainFromObjects(sPhysModel *model, int subModId);

// phoprop.cpp: the rope (PhysRope property) hung from its object's
// position (DeployRope, Dromed.exe 0x00520350).
int DeployRope(sPhysObjModel *model);

// phmoapi.cpp
mxs_vector PlayerGetEyeOffset(void);

// phmotion.cpp (cPlayerMotion; motions: phmodata.h ePlayerMotion)
void PlayerMotionActivate(int motion);
int PlayerMotionGetActive(void);
void PlayerMotionSetRest(int motion);
int PlayerMotionGetRest(void);
void PlayerMotionGetOffset(int subModId, mxs_vector *offset);
void PlayerMotionUpdate(float dt);
void PlayerMotionReset(void);

// plyrmov.cpp (cPlayerMovement)
void PlayerMovementReset(void);
void PlayerMovementUpdate(void);
void PlayerMovementLeaveGround(void);
void PlayerMovementLandOnGround(void);
void PlayerMovementSetGroundObj(int onGround);
int PlayerMovementOnGround(void);
// cPlayerMovement::SetLastFoot: the foot's last step there and then.
void PlayerMovementSetLastFoot(const mxs_vector &foot, long time);

// plyrmode.cpp (cPlayerMode)
enum ePlayerMode {
    kPM_Stand,
    kPM_Crouch,
    kPM_Swim,
    kPM_Climb,
    kPM_BodyCarry,
    kPM_Slide,
    kPM_Jump,
    kPM_Dead
};
ePlayerMode GetPlayerMode(void);
void SetPlayerMode(ePlayerMode mode);
float GetTransSpeedScale(void);
float GetRotSpeedScale(void);
void SetForceSidestepState(int slide);
void SetForwardState(float forward);
void SetSidestepState(float sidestep);
void SetCreepState(int creep);
void SetTurningState(float turning);
void UpdatePlayerSpeed(void);
int IsLeaning(void);
void SetJumpState(int jumping);
int IsJumping(void);
void SetLeaningState(int leaning);
void PlayerModeActivateStrideMotion(int left);
void PlayerModeActivateLandingMotion(void);
void PlayerModeActivateRestMotion(void);
void PlayerModeReset(void);

// Port stand-ins (UnportedInput.cpp) for the physics' rotational
// control of the player's head submodel (phcore.cpp): rad/s about axis 0
// (bank) or 1 (pitch); stopped, or all zeroed.
void PhysAxisControlSubModRotationalVelocity(int submod, int axis, float speed);
void PhysStopControlRotationalVelocity(void);
void PhysZeroRotationalVelocity(void);

#endif
