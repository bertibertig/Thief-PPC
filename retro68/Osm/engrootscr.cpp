// Thief PPC: r:\prj\campatch\scripts\rel_h\engscrpt.h's code (see
// engrootscr.h), as compiled into miss01.osm.

#include "engrootscr.h"

// The handlers: nothing.
void cScr_EngineRootScript::OnTweqComplete_(sTweqMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnNowLocked_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnNowUnlocked_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnSoundDone_(sSoundDoneMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnSchemaDone_(sSchemaDoneMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnQuestChange_(sQuestMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnSim_(sSimMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnMotionStart_(sBodyMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnMotionEnd_(sBodyMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnMotionFlagReached_(sBodyMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnCreate_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnDestroy_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnFrobToolBegin_(sFrobMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnFrobToolEnd_(sFrobMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnFrobWorldBegin_(sFrobMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnFrobWorldEnd_(sFrobMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnFrobInvBegin_(sFrobMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnFrobInvEnd_(sFrobMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnWorldFocus_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnWorldDeFocus_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnWorldSelect_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnWorldDeSelect_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnInvFocus_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnInvDeFocus_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnInvSelect_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnInvDeSelect_(sScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnCombine_(sCombineScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnContainer_(sContainerScrMsg &, cMultiParm *) {}
void cScr_EngineRootScript::OnContained_(sContainedScrMsg &, cMultiParm *) {}

// miss01.osm 0x10002B30
void cScr_EngineRootScript::DoAddMsgMaps()
{
    cScript::DoAddMsgMaps();
    AddMsgMapEntry("TweqComplete", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteTweqComplete));
    AddMsgMapEntry("NowLocked", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteNowLocked));
    AddMsgMapEntry("NowUnlocked", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteNowUnlocked));
    AddMsgMapEntry("SoundDone", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteSoundDone));
    AddMsgMapEntry("SchemaDone", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteSchemaDone));
    AddMsgMapEntry("QuestChange", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteQuestChange));
    AddMsgMapEntry("Sim", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteSim));
    AddMsgMapEntry("Combine", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteCombine));
    AddMsgMapEntry("Container", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteContainer));
    AddMsgMapEntry("Contained", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteContained));
    AddMsgMapEntry("MotionStart", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteMotionStart));
    AddMsgMapEntry("MotionEnd", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteMotionEnd));
    AddMsgMapEntry("MotionFlagReached", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteMotionFlagReached));
    AddMsgMapEntry("Create", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteCreate));
    AddMsgMapEntry("Destroy", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteDestroy));
    AddMsgMapEntry("FrobToolBegin", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteFrobToolBegin));
    AddMsgMapEntry("FrobToolEnd", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteFrobToolEnd));
    AddMsgMapEntry("FrobWorldBegin", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteFrobWorldBegin));
    AddMsgMapEntry("FrobWorldEnd", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteFrobWorldEnd));
    AddMsgMapEntry("FrobInvBegin", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteFrobInvBegin));
    AddMsgMapEntry("FrobInvEnd", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteFrobInvEnd));
    AddMsgMapEntry("WorldFocus", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteWorldFocus));
    AddMsgMapEntry("WorldDeFocus", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteWorldDeFocus));
    AddMsgMapEntry("WorldSelect", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteWorldSelect));
    AddMsgMapEntry("WorldDeSelect", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteWorldDeSelect));
    AddMsgMapEntry("InvFocus", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteInvFocus));
    AddMsgMapEntry("InvDeFocus", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteInvDeFocus));
    AddMsgMapEntry("InvSelect", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteInvSelect));
    AddMsgMapEntry("InvDeSelect", SCRIPT_ROUTER(&cScr_EngineRootScript::RouteInvDeSelect));
}

// The routers: the message as its type, to the handler.
void cScr_EngineRootScript::RouteTweqComplete(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnTweqComplete_(*static_cast<sTweqMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteNowLocked(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnNowLocked_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteNowUnlocked(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnNowUnlocked_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteSoundDone(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnSoundDone_(*static_cast<sSoundDoneMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteSchemaDone(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnSchemaDone_(*static_cast<sSchemaDoneMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteQuestChange(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnQuestChange_(*static_cast<sQuestMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteSim(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnSim_(*static_cast<sSimMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteMotionStart(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnMotionStart_(*static_cast<sBodyMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteMotionEnd(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnMotionEnd_(*static_cast<sBodyMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteMotionFlagReached(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnMotionFlagReached_(*static_cast<sBodyMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteCreate(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnCreate_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteDestroy(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnDestroy_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteFrobToolBegin(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnFrobToolBegin_(*static_cast<sFrobMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteFrobToolEnd(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnFrobToolEnd_(*static_cast<sFrobMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteFrobWorldBegin(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnFrobWorldBegin_(*static_cast<sFrobMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteFrobWorldEnd(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnFrobWorldEnd_(*static_cast<sFrobMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteFrobInvBegin(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnFrobInvBegin_(*static_cast<sFrobMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteFrobInvEnd(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnFrobInvEnd_(*static_cast<sFrobMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteWorldFocus(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnWorldFocus_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteWorldDeFocus(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnWorldDeFocus_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteWorldSelect(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnWorldSelect_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteWorldDeSelect(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnWorldDeSelect_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteInvFocus(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnInvFocus_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteInvDeFocus(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnInvDeFocus_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteInvSelect(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnInvSelect_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteInvDeSelect(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnInvDeSelect_(*pMsg, pReply);
}

void cScr_EngineRootScript::RouteCombine(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnCombine_(*static_cast<sCombineScrMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteContainer(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnContainer_(*static_cast<sContainerScrMsg *>(pMsg), pReply);
}

void cScr_EngineRootScript::RouteContained(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnContained_(*static_cast<sContainedScrMsg *>(pMsg), pReply);
}
