// Thief PPC: the physics model (src\physics phmod.h, phmodsph.h, phdyn.h,
// phctrl.h, phcontct.h, phclsn.h, physapi.h), the part the player needs:
// one sphere model with the player's five submodels, its dynamics,
// velocity controls, terrain contacts and constraints, and the terrain
// collisions of a frame. Objects and creatures have no physics yet
// (docs/todo.md); the classes of the original are plain structs here.
#ifndef PHMOD_H
#define PHMOD_H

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

enum ePhysModelType {
    kPMT_Sphere,
    kPMT_Point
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
};

enum ePhysClsnType {
    kPC_TerrainFace,
    kPC_TerrainEdge,
    kPC_TerrainVertex
};

// cPhysClsn of a terrain collision.
struct sPhysClsn {
    ePhysClsnType type;
    float t0, dt;              // happens at t0 + dt in the frame
    mxs_vector clsnPt;         // where it touches
    int subModId;
    mxs_vector loc;            // the submodel's centre then
    short cell, poly;          // the polygon (faces; edges and vertices: one of theirs)
    mxs_vector edgeStart, edgeEnd, vertex;
    mxs_vector normal;
};

// The player's model, NULL before PhysCreateDefaultPlayer.
extern sPhysModel *g_pPlayerModel;

// phutils.cpp
void PhysRemNormComp(mxs_vector *vec, const mxs_vector *normList, int size);
void PhysRemNormComp(mxs_vector *vec, const mxs_vector &norm);
void PhysRemNormComp(mxs_vector *vec, const mxs_vector &norm1, const mxs_vector &norm2);

// phcontct.cpp
void PhysMakeFaceContact(sPhysFaceContact *contact, int cell, int poly);
mxs_vector PhysEdgeNormal(const sPhysEdgeContact *edge, const mxs_vector &pt);
float PhysEdgeDist(const sPhysEdgeContact *edge, const mxs_vector &pt);
mxs_vector PhysVertexNormal(const sPhysVertexContact *vertex, const mxs_vector &pt);

// phmod.cpp
void PhysSetLocation(Location *loc, const mxs_vector &vec);
void PhysClearConstraints(sPhysModel *model);
void PhysAddConstraint(sPhysModel *model, int subModId, const mxs_vector &norm);
void PhysApplyConstraints(sPhysModel *model, mxs_vector *vec);
void PhysApplyConstraints(sPhysModel *model, int subModId, mxs_vector *vec);
void PhysUpdateModel(sPhysModel *model, float dt);
int PhysCreateFaceContact(sPhysModel *model, int subModId, int cell, int poly);
void PhysCreateEdgeContact(sPhysModel *model, int subModId, const mxs_vector &start, const mxs_vector &end);
void PhysCreateVertexContact(sPhysModel *model, int subModId, const mxs_vector &point);
void PhysDestroyFaceContact(sPhysModel *model, int subModId, int index);
void PhysDestroyAllTerrainContacts(sPhysModel *model, int subModId);
int PhysInTerrainContact(const sPhysModel *model);

// phmodsph.cpp
int PhysCheckTerrainCollision(sPhysModel *model, int subModId, float t0, float dt, sPhysClsn *clsn);
float PhysTerrainDistance(const sPhysModel *model, int subModId, const sPhysFaceContact *face);

// phctrl.cpp
void PhysCtrlSetVelocity(sPhysModel *model, int axis, float speed, float rate);
void PhysCtrlStopVelocity(sPhysModel *model, int axis);
void PhysCtrlControlVelocity(sPhysModel *model);

// phcore.cpp
void PhysUpdate(long dtMsec);
void PhysEmergencyStop(sPhysModel *model, int subModId);

// physapi.cpp
void PhysCreateDefaultPlayer(const mxs_vector &pos, float heading);
void PhysDestroyPlayer(void);
int PhysGetFriction(sPhysModel *model, float *friction);
void PhysAxisControlVelocity(int axis, float speed);
void PhysStopAxisControlVelocity(int axis);
// The camera: the head submodel and the facing (camera.c CameraUpdate,
// phmoapi.cpp PhysAdjustPlayerHead).
void PhysGetPlayerEye(mxs_vector *pos, float *heading, float *pitch, float *bank);
int PhysObjOnGround(const sPhysModel *model);
void PhysPlayerJump(float jumpSpeed);

// phmoapi.cpp
mxs_vector PlayerGetEyeOffset(void);
void PhysAdjustPlayerHead(mxs_vector *pos, float *heading, float *pitch, float *bank);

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
