// Thief PPC: the loop client and loop mode IDs of 1.37 (in the original
// each in its module's header: basemode.h, gamemode.h, simloop.h,
// physloop.h, plyrloop.h, rendloop.h, scrnloop.h, uiloop.h, drkloop.h,
// ...), and the client descriptions the loop factories hold. A mode's list
// may name a client that is not reconstructed yet: the dispatcher skips an
// ID with neither client nor mode (loopids.cpp defines those IDs).
#ifndef LOOPIDS_H
#define LOOPIDS_H

#include "looptype.h"

// Modes.
DECLARE_LG_GUID(LOOPID_BaseMode);
DECLARE_LG_GUID(LOOPID_GameMode);
DECLARE_LG_GUID(LOOPID_DarkGameClients);  // "Dark Game mode clients"
DECLARE_LG_GUID(LOOPID_DarkBaseClients);  // "Dark Base mode clients"
DECLARE_LG_GUID(LOOPID_EngineFeatClients); // engfeat.cpp's "Dark Base mode clients"

// Clients reconstructed (in part).
DECLARE_LG_GUID(LOOPID_Base);       // basemode.cpp
DECLARE_LG_GUID(LOOPID_Game);       // gamemode.cpp
DECLARE_LG_GUID(LOOPID_SimLoop);    // simloop.cpp
DECLARE_LG_GUID(LOOPID_Physics);    // physloop.cpp
DECLARE_LG_GUID(LOOPID_PhysicsBase); // physloop.cpp
DECLARE_LG_GUID(LOOPID_Player);     // plyrloop.cpp
DECLARE_LG_GUID(LOOPID_Render);     // rendloop.cpp
DECLARE_LG_GUID(LOOPID_RenderBase); // rendloop.cpp
DECLARE_LG_GUID(LOOPID_ScrnMan);    // scrnloop.cpp
DECLARE_LG_GUID(LOOPID_UI);         // uiloop.cpp (stand-in)
DECLARE_LG_GUID(LOOPID_DarkSim);    // drksloop.cpp
DECLARE_LG_GUID(LOOPID_DarkRender); // drkrloop.cpp
DECLARE_LG_GUID(LOOPID_EngineFeatures); // engfeat.cpp

// Clients not reconstructed yet (loopids.cpp).
DECLARE_LG_GUID(LOOPID_Test);
DECLARE_LG_GUID(LOOPID_AI);
DECLARE_LG_GUID(LOOPID_WR);
DECLARE_LG_GUID(LOOPID_Schema);
DECLARE_LG_GUID(LOOPID_Sound);
DECLARE_LG_GUID(LOOPID_ActReact);
DECLARE_LG_GUID(LOOPID_Room);
DECLARE_LG_GUID(LOOPID_Biped);
DECLARE_LG_GUID(LOOPID_AnimTexture);
DECLARE_LG_GUID(LOOPID_Resource);
DECLARE_LG_GUID(LOOPID_EngineRenderFeatures);
DECLARE_LG_GUID(LOOPID_SimFinish); // simloop.h's "Sim Finish" client

extern const sLoopClientDesc BaseLoopClientDesc;
extern const sLoopClientDesc GameLoopClientDesc;
extern const sLoopClientDesc SimLoopClientDesc;
extern const sLoopClientDesc PhysicsLoopClientDesc;
extern const sLoopClientDesc PhysicsBaseLoopClientDesc;
extern const sLoopClientDesc PlayerLoopClientDesc;
extern const sLoopClientDesc RenderLoopClientDesc;
extern const sLoopClientDesc RenderBaseLoopClientDesc;
extern const sLoopClientDesc ScrnManClientDesc;
extern const sLoopClientDesc UILoopClientDesc;
extern const sLoopClientDesc DarkSimLoopClientDesc;
extern const sLoopClientDesc DarkRenderLoopClientDesc;

// loopapp.cpp: the loop's application member.
DECLARE_LG_GUID(IID_LoopApp);
void LoopAppCreate(void);

extern sLoopModeDesc BaseLoopMode;
extern sLoopModeDesc GameLoopMode;

#endif
