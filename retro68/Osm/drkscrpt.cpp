// Thief PPC: r:\prj\campatch\scripts\rel_h\drkscrpt.h's code (see
// drkscrpt.h), as compiled into miss01.osm.

#include "drkscrpt.h"

// The handlers: nothing.
void cScr_RootScript::OnDamage_(sDamageScrMsg &, cMultiParm *) {}
void cScr_RootScript::OnSlain_(sSlayMsg &, cMultiParm *) {}
void cScr_RootScript::OnReportMessage_(sReportMsg &, cMultiParm *) {}
void cScr_RootScript::OnDifficulty_(sDiffScrMsg &, cMultiParm *) {}

// miss01.osm 0x100034F0
void cScr_RootScript::DoAddMsgMaps()
{
    cScr_EngineRootScript::DoAddMsgMaps();
    AddMsgMapEntry("Damage", SCRIPT_ROUTER(&cScr_RootScript::RouteDamage));
    AddMsgMapEntry("Slain", SCRIPT_ROUTER(&cScr_RootScript::RouteSlain));
    AddMsgMapEntry("ReportMessage", SCRIPT_ROUTER(&cScr_RootScript::RouteReportMessage));
    AddMsgMapEntry("Difficulty", SCRIPT_ROUTER(&cScr_RootScript::RouteDifficulty));
}

void cScr_RootScript::RouteDamage(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnDamage_(*static_cast<sDamageScrMsg *>(pMsg), pReply);
}

void cScr_RootScript::RouteSlain(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnSlain_(*static_cast<sSlayMsg *>(pMsg), pReply);
}

void cScr_RootScript::RouteReportMessage(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnReportMessage_(*static_cast<sReportMsg *>(pMsg), pReply);
}

void cScr_RootScript::RouteDifficulty(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnDifficulty_(*static_cast<sDiffScrMsg *>(pMsg), pReply);
}
