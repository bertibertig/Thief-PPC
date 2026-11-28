// Thief PPC: stand-in registration of the game files' properties and
// relations whose modules are not reconstructed yet (UnportedProps.h).
//
// The rows are read from Dromed.exe 1.37 (docs/findings.md "Property and
// relation registration"): the address of each sPropertyDesc or
// sRelationDesc, its flags and versions, the creator its module calls
// (which gives the kind and the store, the impl argument at the call), and
// for structures the size and the block version the module's data ops
// write (1000 and up: ops with their own serializer, e.g. PhysType 1001).
// Layouts come from the type's structure description (sdesc) where it
// covers the whole block; a row marked "layout:" has bytes that no sdesc
// field describes, left as read (raw) until the module comes. Relations
// take name, version and data size from the files where the descriptor
// is built on the stack (marked "desc not located"); their query cases
// are then all four (a superset of the original's).
//
// Left out: properties the port's own modules make (SymName, DonorType,
// Transient, Immobile, the Diff* properties, Position, Scripts; the relation
// PlayerFactory), the MetaProp relation, and
// Firer's linked property (linkprop, with its first user).
//
// Types: the structure description a property or relation's data has
// (kTypes; ScriptParams Label, KeyDst/KeySrc sKeyInfo, registered here as
// lockprop's KeyInfoInit does) for the scripts' field access (sdesc).
// GameName and GameDesc are registered with the game strings as
// "objnames" and "objdescs" (namedesc's creators do this in 1.37).

#include "UnportedProps.h"

#include <string.h>

#include "appagg.h"
#include "dataops_.h"
#include "linkman.h"
#include "propert_.h"
#include "propman.h"
#include "propstor.h"
#include "gamestr.h"
#include "relation.h"
#include "sdestool.h"

DEFINE_LG_GUID(IID_IUnportedBlockProperty, 0x31F);

enum { kUPInt, kUPBool, kUPFloat, kUPLabel, kUPVector, kUPString, kUPBlock };

struct sUnportedProp {
    ulong address;       // the sPropertyDesc in Dromed.exe
    sPropertyDesc desc;
    uchar kind;
    uchar impl;          // ePropertyImpl
    ushort size;         // kUPBlock: bytes
    ushort version;      // kUPBlock: the block version the ops write
    const char *layout;  // kUPBlock: DataOpsSwapLE layout
};

struct sUnportedRelation {
    ulong address;       // the sRelationDesc in Dromed.exe (0: on the stack)
    sRelationDesc desc;
    ulong size;          // data bytes per link
    ulong dataFlags;     // eRelationDataFlags
    ulong version;       // the data ops' own version (0: the size)
    const char *layout;
    ulong qcases;
};

static const sUnportedProp kProps[] = {
    // aialtrsp
    { 0x006BAF30, { "AI_AlrtRsp", 0x0, NULL, 0, 0 }, kUPBlock, 2, 2104, 2104, "2l16bl256bl256bl256bl256bl256bl776b" }, // layout: gaps 920
    // aiavoid
    { 0x006B4A78, { "AI_ObjAvoid", 0x0, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "4bl" }, // layout: gaps 4
    // aibassns
    { 0x006C6040, { "AI_FreeKnow", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x006C60A0, { "AI_LaunchVis", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    { 0x006C6070, { "AI_SeesPrj", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    // aibdyrsp
    { 0x006BB6A0, { "AI_BodyRsp", 0x0, NULL, 0, 0 }, kUPBlock, 2, 2100, 2100, NULL }, // layout: no sdesc
    // aicbhtoh
    { 0x006B8AF8, { "HTHAudioResp", 0x0, NULL, 0, 0 }, kUPVector, 3, 0, 0, NULL },
    { 0x006B8AC8, { "HTHCombatDist", 0x0, NULL, 0, 0 }, kUPVector, 3, 0, 0, NULL },
    { 0x006B8B58, { "HTHGruntAlways", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    { 0x006B8B88, { "HTHModeOverride", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x006B8B28, { "HTHMotionResp", 0x0, NULL, 0, 0 }, kUPVector, 3, 0, 0, NULL },
    // aicbtrsp
    { 0x006BBF58, { "AI_CbtRsp", 0x0, NULL, 0, 0 }, kUPBlock, 2, 2100, 2100, "20bl256bl256bl256bl256bl256bl776b" }, // layout: gaps 924
    // aiflee
    { 0x006BCBB0, { "AI_FleeConds", 0x0, NULL, 0, 0 }, kUPBlock, 2, 12, 12, "4b2l" }, // layout: gaps 4
    { 0x006BCD00, { "AI_FleePoint", 0x10, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    // aifreeze
    { 0x006BD378, { "AI_Frozen", 0x10, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "2l" },
    // aiidle
    { 0x006BD750, { "AI_IdlRetOrg", 0x0, NULL, 0, 0 }, kUPBool, 2, 0, 0, NULL },
    { 0x006BD640, { "AI_IdleDirs", 0x0, NULL, 0, 0 }, kUPBlock, 2, 40, 40, "8l8b" }, // layout: gaps 8
    { 0x006BD720, { "AI_IdleOrgn", 0x10, NULL, 0, 0 }, kUPBlock, 2, 16, 16, "4l" },
    // aiinform
    { 0x006B64C8, { "AI_InfDly", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006B64F8, { "AI_InfDst", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006B6528, { "AI_InfExp", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006B6498, { "AI_InfMxP", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006B6468, { "AI_InfOtr", 0x0, NULL, 0, 0 }, kUPBool, 2, 0, 0, NULL },
    { 0x006B6188, { "AI_InfRsp", 0x0, NULL, 0, 0 }, kUPBlock, 2, 2108, 2108, "2l20bl256bl1816b" }, // layout: gaps 1708
    // ailisten
    { 0x006BD9F0, { "AI_SigRsp", 0x0, NULL, 0, 0 }, kUPBlock, 2, 2132, 2132, "32bl16bl256bl256bl256bl256bl256bl776b" }, // layout: gaps 920
    // aincbdmg
    { 0x006BE158, { "AI_NCDmRsp", 0x0, NULL, 0, 0 }, kUPBool, 2, 0, 0, NULL },
    // aiprabil
    { 0x006C1170, { "AI_Fidget", 0x0, NULL, 0, 0 }, kUPBool, 2, 0, 0, NULL },
    { 0x006C11A0, { "AI_InvKnd", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    { 0x006C1248, { "AI_NonHst", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    { 0x006C1110, { "AI_Patrol", 0x0, NULL, 0, 0 }, kUPBool, 2, 0, 0, NULL },
    { 0x006C1140, { "AI_PtrlRnd", 0x0, NULL, 0, 0 }, kUPBool, 2, 0, 0, NULL },
    // aiprattr
    { 0x006C4928, { "AI_Aggression", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    { 0x006C4A18, { "AI_Aptitude", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    { 0x006C49E8, { "AI_Defensive", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    { 0x006C4958, { "AI_Dodginess", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    { 0x006C48F8, { "AI_Hearing", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    { 0x006C4988, { "AI_Sloth", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    { 0x006C49B8, { "AI_Verbosity", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    { 0x006C48C8, { "AI_Vision", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    // aiprconv
    { 0x006C1528, { "AI_Converation", 0x0, NULL, 0, 0 }, kUPBlock, 2, 19332, 19332, NULL }, // layout: no sdesc
    { 0x006C1558, { "AI_SaveConverse", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    // aiprcore
    { 0x006C17E8, { "AI", 0x0, NULL, 0, 0 }, kUPBlock, 2, 32, 32, "32b" },
    { 0x006C3108, { "AI_AlSnMul", 0x0, NULL, 0, 0 }, kUPBlock, 2, 68, 68, "17l" },
    { 0x006C1E38, { "AI_AlertCap", 0x0, NULL, 0, 0 }, kUPBlock, 2, 12, 12, "3l" },
    { 0x006C1D50, { "AI_Alertness", 0x10, NULL, 2, 1 }, kUPBlock, 2, 8, 8, "2l" },
    { 0x006C3AE8, { "AI_AwareCap", 0x0, NULL, 0, 0 }, kUPBlock, 2, 16, 16, "3l4b" }, // layout: gaps 4
    { 0x006C1F70, { "AI_AwrDel2", 0x0, NULL, 0, 0 }, kUPBlock, 2, 20, 20, "5l" },
    { 0x006C18B0, { "AI_Efficiency", 0x0, NULL, 0, 0 }, kUPBlock, 2, 36, 36, "9l" },
    { 0x006C22B0, { "AI_Mode", 0x10, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    { 0x006C1D10, { "AI_MotTags", 0x0, NULL, 0, 0 }, kUPString, 2, 0, 0, NULL },
    { 0x006C1B80, { "AI_MoveSpeed", 0x0, NULL, 0, 0 }, kUPFloat, 2, 0, 0, NULL },
    { 0x006C1B50, { "AI_MoveZOffset", 0x0, NULL, 0, 0 }, kUPFloat, 2, 0, 0, NULL },
    { 0x006C1CE0, { "AI_SndTags", 0x0, NULL, 0, 0 }, kUPString, 2, 0, 0, NULL },
    { 0x006C1CB0, { "AI_StandTags", 0x0, NULL, 0, 0 }, kUPString, 2, 0, 0, NULL },
    { 0x006C1BE0, { "AI_Team", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006C1BB0, { "AI_TurnRate", 0x0, NULL, 0, 0 }, kUPFloat, 2, 0, 0, NULL },
    { 0x006C3788, { "AI_VisCtrl", 0x0, NULL, 0, 0 }, kUPBlock, 2, 48, 48, NULL }, // layout: no sdesc
    { 0x006C23C0, { "AI_VisDesc", 0x0, NULL, 0, 0 }, kUPBlock, 2, 236, 236, "32b51l" }, // layout: gaps 32
    { 0x006C35A8, { "AI_VisModifier", 0x0, NULL, 1, 1 }, kUPBlock, 2, 24, 24, NULL }, // layout: no sdesc
    { 0x006C2368, { "AI_VisType", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    // aiprdev
    { 0x006C4668, { "AI_Camera", 0x10, NULL, 0, 0 }, kUPBlock, 2, 12, 12, "3l" },
    { 0x006C44A8, { "AI_Device", 0x10, NULL, 0, 0 }, kUPBlock, 2, 24, 24, "6l" },
    { 0x006C4548, { "AI_Turret", 0x10, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "l" },
    // aiprrngd
    { 0x006C5158, { "AICoverPt", 0x11, NULL, 1, 0 }, kUPBlock, 2, 12, 12, "3l" },
    { 0x006C5418, { "AIRCProp", 0x11, NULL, 1, 0 }, kUPBlock, 2, 24, 24, "6l" },
    { 0x006C5038, { "AIVantagePt", 0x11, NULL, 1, 0 }, kUPBlock, 2, 8, 8, "2l" },
    { 0x006C5238, { "AngleLimit", 0x11, NULL, 1, 0 }, kUPBlock, 2, 8, 8, "2l" },
    // aiprutil
    { 0x006C5A90, { "AI_SndType", 0x0, NULL, 2, 1 }, kUPBlock, 2, 40, 40, "l36b" }, // layout: gaps 4
    { 0x006C5B88, { "StimKO", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    // aipthfnd
    { 0x006C0900, { "AI_UsesDoors", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    // aipthobb
    { 0x006C0BC0, { "AI_ObjPathable", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    // aisgtcst
    { 0x006C6EA8, { "AI_BlkVis", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, NULL }, // layout: no sdesc
    // aisound
    { 0x006B7990, { "AI_BcstSet", 0x0, NULL, 0, 0 }, kUPBlock, 2, 708, 708, "3l80b2l80b2l80b2l80b2l80b2l80b2l80b2l80b" },
    // aistun
    { 0x006B87C0, { "AISuprise", 0x0, NULL, 0, 0 }, kUPVector, 1, 0, 0, NULL },
    // aithreat
    { 0x006BE470, { "AI_ThrtRsp", 0x0, NULL, 0, 0 }, kUPBlock, 2, 2104, 2104, "l20bl256bl256bl256bl256bl256bl776b" }, // layout: gaps 924
    // aiwatch
    { 0x006BEBB0, { "AI_WtchPnt", 0x0, NULL, 0, 0 }, kUPBlock, 2, 2196, 2196, "60b3l4b7l4b3l256bl256bl256bl256bl256bl256bl516b" }, // layout: gaps 776
    // ambprop
    { 0x0069F1A0, { "AmbientHacked", 0x15, NULL, 0, 0 }, kUPBlock, 2, 60, 60, NULL }, // layout: no sdesc
    // antxscpt
    { 0x006CDEE0, { "TextureRadius", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    // autovbr
    { 0x0076EB40, { "AutoVBR", 0x0, NULL, 0, 0 }, kUPLabel, 2, 0, 0, NULL },
    // brprop
    { 0x0077C3F8, { "HasBrush", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    // collprop
    { 0x006D50F8, { "CollisionType", 0x10, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    // contain
    { 0x006C7BE8, { "CombineType", 0x0, NULL, 0, 0 }, kUPLabel, 2, 0, 0, NULL },
    { 0x006C7C18, { "StackCount", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    // cretprop
    { 0x006E1990, { "Creature", 0x55, NULL, 1, 0 }, kUPBlock, 2, 4, 8, NULL }, // layout: no sdesc
    { 0x006E1A38, { "CretPose", 0x0, NULL, 0, 1 }, kUPBlock, 2, 96, 96, "l80b3l" },
    { 0x006E1BE0, { "NonPhysCreature", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    // daifrog
    { 0x007844F0, { "DAI_FrogExpl", 0x0, NULL, 0, 0 }, kUPFloat, 3, 0, 0, NULL },
    // dmgmodel
    { 0x006A0C18, { "DeathStage", 0x1, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    // dmgprop
    { 0x006A0DD8, { "SlayResult", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x006A0D78, { "WeaponDamage", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x006A0DA8, { "WeaponType", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    // doorprop
    { 0x006C8800, { "RotDoor", 0x11, NULL, 1, 0 }, kUPBlock, 2, 110, 1001, NULL }, // layout: no sdesc
    { 0x006C8B88, { "TransDoor", 0x11, NULL, 1, 0 }, kUPBlock, 2, 94, 1000, NULL }, // layout: no sdesc
    // drkamap
    { 0x0077D520, { "Automap", 0x0, NULL, 2, 0 }, kUPBlock, 2, 8, 8, NULL }, // layout: no sdesc
    // drkbreth
    { 0x0077DA10, { "AirSupply", 0x10, NULL, 0, 0 }, kUPInt, 1, 0, 0, NULL },
    { 0x0077D8A0, { "BreathConfig", 0x0, NULL, 0, 0 }, kUPBlock, 2, 16, 16, "4l" },
    // drkcmbat
    { 0x0077DD88, { "BloodCause", 0x0, NULL, 0, 0 }, kUPBool, 1, 0, 0, NULL },
    { 0x0077DDB8, { "BloodMaxDmg", 0x0, NULL, 0, 0 }, kUPInt, 1, 0, 0, NULL },
    { 0x0077DD58, { "BloodType", 0x0, NULL, 0, 0 }, kUPString, 1, 0, 0, NULL },
    { 0x0077DC40, { "ParticleType", 0x0, NULL, 0, 0 }, kUPString, 3, 0, 0, NULL },
    // drkinvpr
    { 0x0077FDF8, { "GameDesc", 0x0, NULL, 1, 0 }, kUPString, 3, 0, 0, NULL },
    { 0x0077FDC8, { "GameName", 0x0, NULL, 1, 0 }, kUPString, 3, 0, 0, NULL },
    { 0x0077FE88, { "InvCycleOrder", 0x0, NULL, 1, 0 }, kUPString, 3, 0, 0, NULL },
    { 0x0077FD98, { "InvType", 0x0, NULL, 1, 0 }, kUPBlock, 2, 4, 4, "l" },
    { 0x0077FE28, { "ItemStore", 0x11, NULL, 1, 0 }, kUPBool, 1, 0, 0, NULL },
    { 0x0077FE58, { "SalePrice", 0x0, NULL, 1, 0 }, kUPInt, 3, 0, 0, NULL },
    // drkinvui
    { 0x0077FFC8, { "NoDrop", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    { 0x00780110, { "ToolReach", 0x0, NULL, 0, 0 }, kUPFloat, 3, 0, 0, NULL },
    // drklinks
    { 0x0077EF88, { "Book", 0x0, NULL, 0, 0 }, kUPString, 3, 0, 0, NULL },
    { 0x0077EFB8, { "BookArt", 0x0, NULL, 0, 0 }, kUPString, 3, 0, 0, NULL },
    { 0x0077F018, { "DesignNote", 0x0, NULL, 0, 0 }, kUPString, 3, 0, 0, NULL },
    { 0x0077F048, { "ScriptTiming", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x0077EF58, { "TerrRepDestroy", 0x0, NULL, 0, 0 }, kUPString, 3, 0, 0, NULL },
    { 0x0077EEF8, { "TerrRepOff", 0x0, NULL, 0, 0 }, kUPString, 3, 0, 0, NULL },
    { 0x0077EF28, { "TerrRepOn", 0x0, NULL, 0, 0 }, kUPString, 3, 0, 0, NULL },
    { 0x0077EFE8, { "TrapQVar", 0x0, NULL, 0, 0 }, kUPString, 3, 0, 0, NULL },
    // drkpwups
    { 0x00780D20, { "NoFlash", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    // drkstats
    { 0x007821C0, { "DarkStat", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    // dumbprox
    { 0x004B97F0, { "Blood", 0x10, NULL, 0, 0 }, kUPBool, 1, 0, 0, NULL },
    { 0x004B97F0, { "Fungus", 0x10, NULL, 0, 0 }, kUPBool, 1, 0, 0, NULL },
    // editsave
    { 0x00771670, { "FromBriefcase", 0x0, NULL, 0, 0 }, kUPBool, 2, 0, 0, NULL },
    // elitprop
    { 0x006A1648, { "ExtraLight", 0x11, NULL, 1, 0 }, kUPBlock, 2, 8, 8, "2l" },
    // engfeat
    { 0x006C9468, { "BashFactor", 0x0, NULL, 0, 0 }, kUPFloat, 3, 0, 0, NULL },
    { 0x006C9498, { "BashParams", 0x0, NULL, 0, 0 }, kUPBlock, 2, 8, 1000, "2l" },
    // esndprop
    { 0x006A1B00, { "Class Tags", 0x0, NULL, 0, 0 }, kUPBlock, 2, 256, 256, "256b" }, // layout: gaps 4
    { 0x006A1B30, { "Material Tags", 0x0, NULL, 0, 0 }, kUPBlock, 2, 256, 256, "256b" }, // layout: gaps 4
    // fasprop
    { 0x006A2368, { "FrameAniConfig", 0x0, NULL, 0, 0 }, kUPBlock, 2, 8, 8, NULL }, // layout: no sdesc
    { 0x006A2338, { "FrameAniState", 0x11, NULL, 0, 0 }, kUPBlock, 2, 16, 16, "8bl4b" }, // layout: gaps 12
    // flowarch
    { 0x006A28D0, { "FlowGroup", 0x81, NULL, 0, 0 }, kUPBlock, 2, 4, 4, NULL }, // layout: no sdesc
    // frobprop
    { 0x006C9A58, { "FrobInfo", 0x0, NULL, 0, 0 }, kUPBlock, 2, 16, 16, "3l4b" }, // layout: gaps 4
    { 0x006C9B70, { "FrobLocally", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    // h2ocolor
    { 0x006A6270, { "FlowColor", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, NULL }, // layout: no sdesc
    { 0x006A5CB0, { "WaterColor", 0x0, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "4bl" }, // layout: gaps 1
    // hdskprop
    { 0x006A6750, { "HeatDisks", 0x11, NULL, 0, 0 }, kUPBlock, 2, 52, 52, "13l" },
    // hpprop
    { 0x006A6898, { "HitPoints", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006A68C8, { "MAX_HP", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    // invlimb
    { 0x006C9F18, { "InvLimbModel", 0x0, NULL, 0, 0 }, kUPLabel, 3, 0, 0, NULL },
    // invrndpr
    { 0x006C9FD8, { "InvRendType", 0x0, NULL, 1, 1 }, kUPBlock, 2, 20, 20, "l16b" },
    // litprop
    { 0x006A78C8, { "AnimLight", 0x11, NULL, 0, 0 }, kUPBlock, 2, 68, 68, "5l4w10l" },
    { 0x006A74E0, { "Light", 0x11, NULL, 0, 0 }, kUPBlock, 2, 20, 20, "5l" },
    { 0x006A75C0, { "LightColor", 0x0, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "2l" },
    { 0x006A78F8, { "Spotlight", 0x0, NULL, 1, 0 }, kUPVector, 3, 0, 0, NULL },
    // lockprop
    { 0x006CA1F0, { "KeyDst", 0x11, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "bwb" },
    { 0x006CA1C0, { "KeySrc", 0x11, NULL, 0, 0 }, kUPBlock, 2, 4, 4, "bwb" },
    { 0x006CA340, { "LockCnt", 0x80, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x006CA310, { "Locked", 0x0, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    // lootprop
    { 0x00783750, { "Loot", 0x0, NULL, 0, 0 }, kUPBlock, 2, 16, 16, "4l" },
    // meshatt
    { 0x006A8BB8, { "MeshAttach", 0x11, NULL, 0, 0 }, kUPBlock, 2, 120, 120, "4l3w2b5l3w2b5l3w2b5l3w2b3l" }, // layout: gaps 8
    // mnamprop
    { 0x006A7FF0, { "ModelName", 0x0, NULL, 0, 0 }, kUPBlock, 2, 16, 16, "16b" },
    // motprop
    { 0x006DEFE0, { "MotActorTagList", 0x0, NULL, 0, 1 }, kUPBlock, 2, 800, 800, "800b" },
    { 0x006DF410, { "MotGaitDesc", 0x0, NULL, 0, 0 }, kUPBlock, 2, 68, 68, "17l" },
    { 0x006DF250, { "MotPhysLimits", 0x0, NULL, 0, 0 }, kUPBlock, 2, 8, 8, NULL }, // layout: no sdesc
    { 0x006DF330, { "MotPlyrLimbOff", 0x0, NULL, 0, 0 }, kUPBlock, 2, 24, 24, "6l" },
    { 0x006DF080, { "MotorController", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x006DF178, { "SwordActionType", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x006DF148, { "TimeWarp", 0x0, NULL, 0, 0 }, kUPFloat, 3, 0, 0, NULL },
    // objtxtrp
    { 0x006AA0E8, { "OTxtRepr0", 0x0, NULL, 0, 0 }, kUPString, 2, 17, 0, NULL },
    { 0x006AA118, { "OTxtRepr1", 0x0, NULL, 0, 0 }, kUPString, 2, 22, 0, NULL },
    { 0x006AA148, { "OTxtRepr2", 0x0, NULL, 0, 0 }, kUPString, 2, 17, 0, NULL },
    { 0x006AA178, { "OTxtRepr3", 0x0, NULL, 0, 0 }, kUPString, 2, 17, 0, NULL },
    // partprop
    { 0x006AA520, { "Particle", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    // pgrpprop
    { 0x006AB0D8, { "PGLaunchInfo", 0x11, NULL, 0, 0 }, kUPBlock, 2, 140, 1000, "19l64b" }, // layout: gaps 64
    { 0x006AA8E0, { "ParticleGroup", 0x11, NULL, 0, 0 }, kUPBlock, 2, 324, 1005, "40b3l8bl24b6l16b6l8b2l20bl60bl20bl44b" }, // layout: gaps 211
    // phmtprop
    { 0x006DAE58, { "MovingTerrain", 0x11, NULL, 1, 0 }, kUPBlock, 2, 8, 8, NULL }, // layout: no sdesc
    // phoprop
    { 0x006D90B0, { "PhysAIColl", 0x0, NULL, 0, 0 }, kUPBlock, 2, 4, 4, NULL }, // layout: no sdesc
    { 0x006D9020, { "PhysExplode", 0x10, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x006D9080, { "PhysFaceVel", 0x11, NULL, 0, 0 }, kUPBool, 3, 0, 0, NULL },
    { 0x006D9050, { "PhysInitVel", 0x10, NULL, 0, 0 }, kUPVector, 3, 0, 0, NULL },
    { 0x006D8D38, { "PhysPPlate", 0x11, NULL, 1, 0 }, kUPBlock, 2, 28, 1000, "5l8b" }, // layout: gaps 8
    { 0x006D8EF0, { "PhysRope", 0x11, NULL, 1, 0 }, kUPBlock, 2, 12, 1001, "3l" },
    // phprop
    { 0x006D98E8, { "PhysAttr", 0x11, NULL, 1, 0 }, kUPBlock, 1, 48, 1000, NULL }, // layout: no sdesc
    { 0x006D9968, { "PhysControl", 0x11, NULL, 1, 0 }, kUPBlock, 1, 40, 1000, NULL }, // layout: no sdesc
    { 0x006D99A8, { "PhysDims", 0x11, NULL, 1, 0 }, kUPBlock, 1, 48, 48, NULL }, // layout: no sdesc
    { 0x006D9928, { "PhysState", 0x11, NULL, 1, 0 }, kUPBlock, 1, 48, 48, NULL }, // layout: no sdesc
    { 0x006D98A8, { "PhysType", 0x11, NULL, 1, 0 }, kUPBlock, 1, 12, 1001, NULL }, // layout: no sdesc
    // phtxtprp
    { 0x006DB650, { "CanAttach", 0x0, NULL, 0, 0 }, kUPBool, 1, 0, 0, NULL },
    { 0x006DB620, { "Climbability", 0x0, NULL, 0, 0 }, kUPFloat, 1, 0, 0, NULL },
    { 0x006DB5F0, { "Elasticity", 0x0, NULL, 0, 0 }, kUPFloat, 1, 0, 0, NULL },
    { 0x006DB5C0, { "Friction", 0x0, NULL, 0, 0 }, kUPFloat, 1, 0, 0, NULL },
    // pick
    { 0x006CA878, { "PickBias", 0x0, NULL, 0, 0 }, kUPFloat, 3, 0, 0, NULL },
    { 0x006CA8A8, { "PickDist", 0x0, NULL, 0, 0 }, kUPFloat, 3, 0, 0, NULL },
    // picklock
    { 0x007838A0, { "PickCfg", 0x0, NULL, 0, 0 }, kUPBlock, 2, 36, 36, "l2w4bl2w4bl2w4b" }, // layout: gaps 9
    { 0x00783870, { "PickSrc", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x007838D0, { "PickState", 0x0, NULL, 0, 0 }, kUPBlock, 2, 16, 16, NULL }, // layout: no sdesc
    // prjctile
    { 0x006CA9D0, { "LauncherMass", 0x0, NULL, 1, 1 }, kUPFloat, 3, 0, 0, NULL },
    // pupprop
    { 0x006ADC58, { "Puppet", 0x15, NULL, 0, 0 }, kUPBlock, 2, 16, 16, NULL }, // layout: no sdesc
    // rendprop
    { 0x006AED08, { "BitmapAnimation", 0x10, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006AEBA0, { "HasRefs", 0x51, NULL, 0, 0 }, kUPBlock, 2, 4, 4, NULL }, // layout: no sdesc
    { 0x006AEDD8, { "JointPos", 0x11, NULL, 0, 0 }, kUPBlock, 2, 24, 24, "6l" },
    { 0x006AEBD0, { "RenderAlpha", 0x0, NULL, 1, 0 }, kUPFloat, 3, 0, 0, NULL },
    { 0x006AEC30, { "RenderType", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x006AEC00, { "SelfIllum", 0x0, NULL, 1, 0 }, kUPFloat, 3, 0, 0, NULL },
    // rndflash
    { 0x006AF668, { "RenderFlash", 0x10, NULL, 0, 0 }, kUPBlock, 2, 28, 28, "4b3l4bl4b" }, // layout: gaps 9
    // roomprop
    { 0x006CF580, { "Acoustics", 0x4, NULL, 2, 0 }, kUPBlock, 2, 12, 12, NULL }, // layout: no sdesc
    { 0x006CF7C0, { "Ambient", 0x4, NULL, 1, 0 }, kUPBlock, 2, 68, 68, NULL }, // layout: no sdesc
    { 0x006CF8A0, { "RoomGrav", 0x4, NULL, 1, 0 }, kUPInt, 2, 0, 0, NULL },
    // scalprop
    { 0x006AF900, { "Scale", 0x11, NULL, 0, 0 }, kUPBlock, 2, 12, 12, "3l" },
    // schprop
    { 0x006B0500, { "SchActionSnd", 0x0, NULL, 0, 0 }, kUPLabel, 2, 0, 0, NULL },
    { 0x006B0530, { "SchAttFac", 0x0, NULL, 0, 0 }, kUPFloat, 2, 0, 0, NULL },
    { 0x006B0470, { "SchLoopParams", 0x0, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "4b2w" }, // layout: gaps 2
    { 0x006B04D0, { "SchMsg", 0x0, NULL, 0, 0 }, kUPLabel, 2, 0, 0, NULL },
    { 0x006B0310, { "SchPlayParams", 0x0, NULL, 0, 0 }, kUPBlock, 2, 20, 20, "5l" },
    { 0x006B04A0, { "SchPriority", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    // simpdmg
    { 0x006B1B38, { "Culpable", 0x0, NULL, 0, 0 }, kUPBool, 2, 0, 0, NULL },
    // slitprop
    { 0x006B1CB0, { "SelfLit", 0x11, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006B1CE0, { "Shadow", 0x11, NULL, 0, 0 }, kUPInt, 1, 0, 0, NULL },
    // sndprop
    { 0x006B1E28, { "CSArrow", 0x0, NULL, 0, 0 }, kUPLabel, 2, 0, 0, NULL },
    { 0x006B1E58, { "CSProjectile", 0x0, NULL, 0, 0 }, kUPLabel, 2, 0, 0, NULL },
    { 0x006B1E88, { "CSProperty", 0x0, NULL, 0, 0 }, kUPLabel, 2, 0, 0, NULL },
    // spchprop
    { 0x006B20E8, { "MaxSpchPause", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006B20B8, { "MinSpchPause", 0x0, NULL, 0, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006B2088, { "SpchVoice", 0x0, NULL, 0, 0 }, kUPLabel, 2, 0, 0, NULL },
    { 0x006B2118, { "VoiceIdx", 0x0, NULL, 0, 0 }, kUPInt, 3, 0, 0, NULL },
    // sprkprop
    { 0x006B28B8, { "Spark", 0x11, NULL, 0, 0 }, kUPBlock, 2, 40, 40, "l5w2b6l" }, // layout: gaps 2
    // tanimprp
    { 0x006B2EA8, { "AnimTex", 0x0, NULL, 0, 0 }, kUPBlock, 2, 8, 8, NULL }, // layout: no sdesc
    // tweqprop
    { 0x006CC798, { "CfgTweq2Emit", 0x0, NULL, 0, 0 }, kUPBlock, 2, 40, 40, NULL }, // layout: no sdesc
    { 0x006CC7D8, { "CfgTweq3Emit", 0x0, NULL, 0, 0 }, kUPBlock, 2, 40, 40, NULL }, // layout: no sdesc
    { 0x006CC818, { "CfgTweq4Emit", 0x0, NULL, 0, 0 }, kUPBlock, 2, 40, 40, NULL }, // layout: no sdesc
    { 0x006CC858, { "CfgTweq5Emit", 0x0, NULL, 0, 0 }, kUPBlock, 2, 40, 40, NULL }, // layout: no sdesc
    { 0x006CC718, { "CfgTweqBlink", 0x0, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "4b2w" }, // layout: gaps 1
    { 0x006CC6D8, { "CfgTweqDelete", 0x0, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "4b2w" }, // layout: gaps 1
    { 0x006CC758, { "CfgTweqEmit", 0x0, NULL, 0, 0 }, kUPBlock, 2, 40, 40, NULL }, // layout: no sdesc
    { 0x006CC658, { "CfgTweqJoints", 0x0, NULL, 0, 0 }, kUPBlock, 2, 132, 132, NULL }, // layout: no sdesc
    { 0x006CC898, { "CfgTweqLock", 0x0, NULL, 0, 0 }, kUPBlock, 2, 32, 32, NULL }, // layout: no sdesc
    { 0x006CC698, { "CfgTweqModels", 0x0, NULL, 0, 0 }, kUPBlock, 2, 104, 104, NULL }, // layout: no sdesc
    { 0x006CC618, { "CfgTweqRotate", 0x0, NULL, 0, 0 }, kUPBlock, 2, 48, 48, NULL }, // layout: no sdesc
    { 0x006CC5D8, { "CfgTweqScale", 0x0, NULL, 0, 0 }, kUPBlock, 2, 48, 48, NULL }, // layout: no sdesc
    { 0x006CCAA8, { "StTweq2Emit", 0x11, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "4b2w" }, // layout: gaps 1
    { 0x006CCAE8, { "StTweq3Emit", 0x11, NULL, 0, 0 }, kUPBlock, 2, 8, 8, NULL }, // layout: no sdesc
    { 0x006CCB28, { "StTweq4Emit", 0x11, NULL, 0, 0 }, kUPBlock, 2, 8, 8, NULL }, // layout: no sdesc
    { 0x006CCB68, { "StTweq5Emit", 0x11, NULL, 0, 0 }, kUPBlock, 2, 8, 8, NULL }, // layout: no sdesc
    { 0x006CCA28, { "StTweqBlink", 0x11, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "4b2w" }, // layout: gaps 1
    { 0x006CC9E8, { "StTweqDelete", 0x11, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "4b2w" }, // layout: gaps 1
    { 0x006CCA68, { "StTweqEmit", 0x11, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "4b2w" }, // layout: gaps 1
    { 0x006CC968, { "StTweqJoints", 0x11, NULL, 0, 0 }, kUPBlock, 2, 28, 28, NULL }, // layout: no sdesc
    { 0x006CCBA8, { "StTweqLock", 0x11, NULL, 0, 0 }, kUPBlock, 2, 12, 12, NULL }, // layout: no sdesc
    { 0x006CC9A8, { "StTweqModels", 0x11, NULL, 0, 0 }, kUPBlock, 2, 8, 8, "4b2w" }, // layout: gaps 1
    { 0x006CC928, { "StTweqRotate", 0x11, NULL, 0, 0 }, kUPBlock, 2, 16, 16, NULL }, // layout: no sdesc
    { 0x006CC8E8, { "StTweqScale", 0x11, NULL, 0, 0 }, kUPBlock, 2, 16, 16, NULL }, // layout: no sdesc
    // weapprop
    { 0x006CDC68, { "BaseWpnDmg", 0x11, NULL, 1, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006CDCF8, { "CurWpnDmg", 0x84, NULL, 1, 0 }, kUPInt, 2, 0, 0, NULL },
    { 0x006CDCC8, { "SwingExpose", 0x0, NULL, 1, 0 }, kUPInt, 3, 0, 0, NULL },
    { 0x006CDC98, { "WpnExposure", 0x0, NULL, 1, 0 }, kUPInt, 3, 0, 0, NULL },
};

static const sUnportedRelation kRelations[] = {
    { 0, { "Contains", 0x0, 0, 0 }, 4, 0x0, 0, "l", 0xF }, // type unknown, qcases assumed, desc not located
    { 0x006B1918, { "Corpse", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xA },
    { 0x006B1978, { "Flinderize", 0x0, 0, 0 }, 24, 0x2, 0, "6l", 0x2 },
    { 0x006B1B08, { "CulpableFor", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0x4 },
    { 0, { "Receptron", 0x0, 1, 0 }, 88, 0x0, 2, NULL, 0xF }, // type unknown, layout raw, qcases assumed, desc not located
    { 0x006D2D50, { "StimSensor", 0x8, 0, 0 }, 4, 0x0, 0, "l", 0xA },
    { 0x006D30B0, { "ReactParam", 0xA, 1, 1 }, 4, 0x0, 0, "l", 0xA },
    { 0x006D3308, { "arSrc", 0x8, 1, 1 }, 12, 0x0, 0, NULL, 0xE }, // type unknown, layout raw
    { 0x006D3458, { "arSrcDesc", 0x8, 0, 0 }, 108, 0x0, 2, NULL, 0xA }, // layout raw
    { 0x006CA970, { "Firer", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed
    { 0x006C9A88, { "FrobProxy", 0x0, 0, 0 }, 4, 0x0, 0, "l", 0x6 },
    { 0x006CDC08, { "CurWeapon", 0x0, 0, 0 }, 4, 0x0, 0, "l", 0x8 },
    { 0, { "Weapon", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "WHInflated", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "WHBlock", 0x0, 0, 0 }, 4, 0x0, 0, "l", 0xF }, // type unknown, qcases assumed, desc not located
    { 0x006CA370, { "Lock", 0x0, 0, 0 }, 4, 0x0, 0, "l", 0xE },
    { 0, { "FlowContact", 0x0, 1, 0 }, 16, 0x0, 0, NULL, 0xF }, // type unknown, layout raw, qcases assumed, desc not located
    { 0, { "ScriptContact", 0x0, 1, 0 }, 16, 0x0, 0, NULL, 0xF }, // type unknown, layout raw, qcases assumed, desc not located
    { 0, { "SoundDescription", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "ControlDevice", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "Route", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0x0077ED2C, { "ScriptParams", 0x0, 0, 0 }, 16, 0x0, 0, NULL, 0xF }, // drklinks' table (qcases 0x6 in 1.37)
    { 0, { "Owns", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "Population", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "Transmute", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "OldConversation", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0x006E0010, { "CreatureAttachment", 0x0, 0, 0 }, 60, 0x2, 0, "2l52b", 0x2 }, // layout gaps 52
    { 0x006E1EB8, { "CorpsePart", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0x2 },
    { 0x00783E98, { "NowPicking", 0x8, 0, 0 }, 4, 0x0, 0, "l", 0x2 },
    { 0x00780D80, { "RenderFlash", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0x2 },
    { 0x00782670, { "VoiceOver", 0x0, 0, 0 }, 4, 0x2, 0, "l", 0x2 },
    { 0x006C1588, { "AIConversationActor", 0x0, 0, 0 }, 4, 0x0, 0, "l", 0x2 },
    { 0x006C4C78, { "AIProjectile", 0x0, 0, 0 }, 52, 0x2, 0, "10l12b", 0xF }, // layout gaps 12
    { 0x006C4C18, { "AIPtDibs", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF },
    { 0, { "AIPatrol", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "AICurrentPatrol", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "AIAttack", 0x0, 0, 0 }, 4, 0x0, 0, "l", 0xF }, // type unknown, qcases assumed, desc not located
    { 0, { "AIRangedWeapon", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "AIFleeSource", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "AIFleeDest", 0x0, 0, 0 }, 12, 0x0, 0, NULL, 0xF }, // type unknown, layout raw, qcases assumed, desc not located
    { 0, { "AINoFlee", 0x0, 0, 0 }, 4, 0x0, 0, "l", 0xF }, // type unknown, qcases assumed, desc not located
    { 0, { "AIWatchObj", 0x0, 0, 0 }, 2196, 0x0, 0, NULL, 0xF }, // type unknown, layout raw, qcases assumed, desc not located
    { 0, { "AIDefendObj", 0x0, 0, 0 }, 236, 0x0, 0, NULL, 0xF }, // type unknown, layout raw, qcases assumed, desc not located
    { 0, { "AICamera", 0x0, 0, 0 }, 128, 0x0, 0, NULL, 0xF }, // type unknown, layout raw, qcases assumed, desc not located
    { 0, { "AIRetreatPtDibs", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "AIVantagePtDibs", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "AIFollowObj", 0x0, 0, 0 }, 40, 0x0, 0, NULL, 0xF }, // type unknown, layout raw, qcases assumed, desc not located
    { 0, { "AIDoor", 0x0, 1, 0 }, 4, 0x0, 0, "l", 0xF }, // type unknown, qcases assumed, desc not located
    { 0, { "AIInvest", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0, { "AIAwareness", 0x0, 0, 0 }, 64, 0x0, 0, NULL, 0xF }, // type unknown, layout raw, qcases assumed, desc not located
    { 0, { "VoiceLink", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF }, // qcases assumed, desc not located
    { 0x006DAC48, { "TPath", 0x0, 0, 0 }, 16, 0x2, 0, "3l4b", 0xF }, // layout gaps 4
    { 0x006DAD98, { "TPathInit", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0xF },
    { 0x006DADF8, { "TPathNext", 0x8, 0, 0 }, 0, 0x0, 0, NULL, 0xF },
    { 0x006D90E0, { "PhysAttach", 0x0, 0, 0 }, 0, 0x0, 0, NULL, 0x6 },
    { 0x006AB418, { "ParticleAttachement", 0x0, 0, 0 }, 16, 0x2, 0, "4l", 0x6 },
};

// The type names (the structure descriptions' names) of the data the
// scripts read and write by field (Property.Get/Set, LinkTools.LinkGetData/
// LinkSetData); the other blocks are "Unported" (no description). From
// 1.37: lockprop's KeyInfoInit (0x004BD260) makes KeySrc and KeyDst
// cKeyInfoProperty (STANDARD_DESCRIBE_TYPE sKeyInfo); drklinks' table
// (0x0077EC18) gives ScriptParams the data type "Label" (16 bytes).
struct sUnportedType {
    const char *name;
    const char *type;
};

static const sUnportedType kTypes[] = {
    { "KeyDst", "sKeyInfo" },
    { "KeySrc", "sKeyInfo" },
    { "ScriptParams", "Label" },
};

static const char *UnportedTypeName(const char *name)
{
    unsigned i;

    for (i = 0; i < sizeof(kTypes) / sizeof(kTypes[0]); ++i) {
        if (strcmp(kTypes[i].name, name) == 0)
            return kTypes[i].type;
    }
    return NULL;
}

// Dromed.exe 0x006CA220 / 0x006CA2E0: sKeyInfo (4 bytes, packed in 1.37:
// MasterBit +0, RegionMask +1, LockID +3), registered by KeyInfoInit.
static sFieldDesc gKeyInfoFields[] = {
    { "MasterBit", kFieldTypeBool, 1, 0, kFieldFlagNone, 0, 0, 0, NULL },
    { "RegionMask", kFieldTypeBits, 2, 1, kFieldFlagUnsigned, 0, 0, 0, NULL },
    { "LockID", kFieldTypeInt, 1, 3, kFieldFlagUnsigned, 0, 0, 0, NULL },
};
static sStructDesc gKeyInfoDesc = { "sKeyInfo", 4, kStructFlagNone, 3, gKeyInfoFields };

enum {
    kNumProps = sizeof(kProps) / sizeof(kProps[0]),
    kNumRelations = sizeof(kRelations) / sizeof(kRelations[0])
};

// Fixed-size data whose ops write a version of their own: the block is
// read and written at its size, whatever the version says.
class cUnportedBlockOps : public cFixedSizeDataOps {
public:
    cUnportedBlockOps(int size, int version, const char *layout)
        : cFixedSizeDataOps(size, layout), m_nVersion(version != 0 ? version : size)
    {
    }

    virtual int Version() { return m_nVersion; }
    virtual HRESULT Read(sDatum *value, IDataOpsFile *file, int)
    {
        if (value->value == NULL)
            *value = New();
        if (file->Read(value->value, m_nSize) != m_nSize)
            return E_FAIL;
        DataOpsSwapLE(value->value, m_nSize, m_pszLayout);
        return S_OK;
    }

private:
    int m_nVersion;
};

typedef cGenericProperty<IUnportedBlockProperty, &IID_IUnportedBlockProperty, void *> cBlockPropertyBase;

// A structure property: its type is its block (as the original's
// sStructDesc-typed properties describe themselves).
class cBlockProperty : public cBlockPropertyBase {
public:
    cBlockProperty(const sPropertyDesc *desc, IPropertyStore *store, ulong size, const char *type)
        : cBlockPropertyBase(desc, store)
    {
        memset(&m_Type, 0, sizeof(m_Type));
        strcpy(m_Type.type, type != NULL ? type : "Unported");
        m_Type.size = size;
    }
    virtual const sPropertyTypeDesc *DescribeType() { return &m_Type; }

private:
    sPropertyTypeDesc m_Type;
};

static IProperty *s_apProps[kNumProps];
static IRelation *s_apRelations[kNumRelations];
static IDataOps *s_apRelationOps[kNumRelations];

static IProperty *MakeBlockProperty(const sUnportedProp *row)
{
    IDataOps *ops = new cUnportedBlockOps(row->size, row->version, row->layout);
    IPropertyStore *store = CreateGenericPropertyStore(row->impl, ops);
    cBlockProperty *prop = new cBlockProperty(&row->desc, store, row->size, UnportedTypeName(row->desc.name));

    ops->Release();
    SafeRelease(store);
    return prop;
}

static IProperty *MakeProperty(const sUnportedProp *row)
{
    switch (row->kind) {
    case kUPInt:
        return CreateIntProperty(&row->desc, row->impl);
    case kUPBool:
        return CreateBoolProperty(&row->desc, row->impl);
    case kUPFloat:
        return CreateFloatProperty(&row->desc, row->impl);
    case kUPLabel:
        return CreateLabelProperty(&row->desc, row->impl);
    case kUPVector:
        return CreateVectorProperty(&row->desc, row->impl);
    case kUPString:
        return CreateStringProperty(&row->desc, row->impl);
    default:
        return MakeBlockProperty(row);
    }
}

// The string property name as the object strings of table (IGameStrings).
static void RegisterGameStringProp(IPropertyManager *propMan, const char *name, const char *table)
{
    IProperty *prop = propMan->GetPropertyNamed(name);
    IStringProperty *strProp;
    IGameStrings *strings;

    if (prop != NULL && prop->QueryInterface(&IID_IStringProperty, (void **)&strProp) >= 0) {
        strings = AppGetObj(IGameStrings);
        if (strings != NULL) {
            strings->RegisterProp(table, strProp);
            strings->Release();
        }
        strProp->Release();
    }
    SafeRelease(prop);
}

void UnportedPropsInit(void)
{
    IPropertyManager *propMan = AppGetObj(IPropertyManager);
    ILinkManager *linkMan = AppGetObj(ILinkManager);
    IProperty *existing;
    IRelation *rel;
    sRelationDataDesc ddesc;
    int i;

    StructDescRegister(&gKeyInfoDesc); // lockprop's KeyInfoInit
    for (i = 0; i < kNumProps; ++i) {
        if (s_apProps[i] != NULL)
            continue;
        existing = propMan->GetPropertyNamed(kProps[i].desc.name);
        if (existing != NULL && existing->GetID() != PROPID_NULL) {
            existing->Release();
            continue;
        }
        SafeRelease(existing);
        s_apProps[i] = MakeProperty(&kProps[i]);
    }
    for (i = 0; i < kNumRelations; ++i) {
        if (s_apRelations[i] != NULL)
            continue;
        rel = linkMan->GetRelationNamed(kRelations[i].desc.name);
        if (rel != NULL && rel->GetID() != RELID_NULL) {
            rel->Release();
            continue;
        }
        SafeRelease(rel);
        memset(&ddesc, 0, sizeof(ddesc));
        if (UnportedTypeName(kRelations[i].desc.name) != NULL)
            strcpy(ddesc.type, UnportedTypeName(kRelations[i].desc.name));
        else
            strcpy(ddesc.type, kRelations[i].size != 0 ? "Unported" : "None");
        ddesc.size = kRelations[i].size;
        ddesc.flags = kRelations[i].dataFlags;
        ddesc.layout = kRelations[i].layout;
        if (kRelations[i].version != 0)
            ddesc.data_ops = new cUnportedBlockOps(ddesc.size, kRelations[i].version, ddesc.layout);
        // The relation keeps the ops pointer without a reference (the
        // original's are static); they go with the relation.
        s_apRelationOps[i] = ddesc.data_ops;
        s_apRelations[i] = CreateStandardRelation(&kRelations[i].desc, &ddesc, kRelations[i].qcases);
    }
    RegisterGameStringProp(propMan, "GameName", "objnames"); // namedesc's CreateGameNameProperty
    RegisterGameStringProp(propMan, "GameDesc", "objdescs"); // CreateDescriptionProperty
    linkMan->Release();
    propMan->Release();
}

void UnportedPropsTerm(void)
{
    int i;

    for (i = 0; i < kNumProps; ++i)
        SafeRelease(s_apProps[i]);
    for (i = 0; i < kNumRelations; ++i) {
        SafeRelease(s_apRelations[i]);
        SafeRelease(s_apRelationOps[i]);
    }
}

int UnportedPropCount(void)
{
    return kNumProps;
}

int UnportedRelationCount(void)
{
    return kNumRelations;
}
