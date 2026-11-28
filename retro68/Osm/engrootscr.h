// Thief PPC: r:\prj\campatch\scripts\rel_h\engscrpt.h: the engine's
// root script class, cScr_EngineRootScript (base cScript), which routes
// the engine's messages to virtual handlers that do nothing; every class
// derives from it through RootScript (drkscrpt.h). The class itself is
// not registered in any module.
//
// miss01.osm: constructor 0x100021B0, GetClassName 0x100032D0
// ("EngineRootScript"), DoAddMsgMaps 0x10002B30 (cScript's, then the
// messages below in that order). Handlers (vtable 0x30 on, in the order
// declared) and routers at the addresses noted. The messages whose
// sender is not ported are bare sScrMsgs for now (osmmsgs.h).
#ifndef ENGROOTSCR_H
#define ENGROOTSCR_H

#include "osmmsgs.h"
#include "quesscpt.h"
#include "scrptbas.h"
#include "simscrm.h"

class cScr_EngineRootScript : public cScript {
public:
    // miss01.osm 0x100021B0
    cScr_EngineRootScript(const char *pszName, ObjID iHostObjId) : cScript(pszName, iHostObjId) {}

    // miss01.osm 0x100032D0
    virtual const char *GetClassName() { return "EngineRootScript"; }

protected:
    virtual void OnTweqComplete_(sTweqMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002790
    virtual void OnNowLocked_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x100027B0
    virtual void OnNowUnlocked_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x100027D0
    virtual void OnSoundDone_(sSoundDoneMsg &msg, cMultiParm *pReply); // miss01.osm 0x100027F0
    virtual void OnSchemaDone_(sSchemaDoneMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002810
    virtual void OnQuestChange_(sQuestMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002830
    virtual void OnSim_(sSimMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002850
    virtual void OnMotionStart_(sBodyMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002870
    virtual void OnMotionEnd_(sBodyMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002890
    virtual void OnMotionFlagReached_(sBodyMsg &msg, cMultiParm *pReply); // miss01.osm 0x100028B0
    virtual void OnCreate_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x100028D0
    virtual void OnDestroy_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x100028F0
    virtual void OnFrobToolBegin_(sFrobMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002910
    virtual void OnFrobToolEnd_(sFrobMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002930
    virtual void OnFrobWorldBegin_(sFrobMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002950
    virtual void OnFrobWorldEnd_(sFrobMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002970
    virtual void OnFrobInvBegin_(sFrobMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002990
    virtual void OnFrobInvEnd_(sFrobMsg &msg, cMultiParm *pReply); // miss01.osm 0x100029B0
    virtual void OnWorldFocus_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x100029D0
    virtual void OnWorldDeFocus_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x100029F0
    virtual void OnWorldSelect_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002A10
    virtual void OnWorldDeSelect_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002A30
    virtual void OnInvFocus_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002A50
    virtual void OnInvDeFocus_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002A70
    virtual void OnInvSelect_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002A90
    virtual void OnInvDeSelect_(sScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002AB0
    virtual void OnCombine_(sCombineScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002AD0
    virtual void OnContainer_(sContainerScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002AF0
    virtual void OnContained_(sContainedScrMsg &msg, cMultiParm *pReply); // miss01.osm 0x10002B10
    virtual void DoAddMsgMaps();

private:
    void RouteTweqComplete(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002D60
    void RouteNowLocked(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002D90
    void RouteNowUnlocked(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002DC0
    void RouteSoundDone(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002DF0
    void RouteSchemaDone(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002E20
    void RouteQuestChange(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002E50
    void RouteSim(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002E80
    void RouteMotionStart(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002EB0
    void RouteMotionEnd(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002EE0
    void RouteMotionFlagReached(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002F10
    void RouteCreate(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002F40
    void RouteDestroy(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002F70
    void RouteFrobToolBegin(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002FA0
    void RouteFrobToolEnd(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10002FD0
    void RouteFrobWorldBegin(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10003000
    void RouteFrobWorldEnd(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10003030
    void RouteFrobInvBegin(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10003060
    void RouteFrobInvEnd(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10003090
    void RouteWorldFocus(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x100030C0
    void RouteWorldDeFocus(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x100030F0
    void RouteWorldSelect(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10003120
    void RouteWorldDeSelect(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10003150
    void RouteInvFocus(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10003180
    void RouteInvDeFocus(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x100031B0
    void RouteInvSelect(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x100031E0
    void RouteInvDeSelect(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10003210
    void RouteCombine(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10003240
    void RouteContainer(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x10003270
    void RouteContained(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x100032A0
};

#endif
