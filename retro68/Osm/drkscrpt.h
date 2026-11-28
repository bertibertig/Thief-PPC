// Thief PPC: r:\prj\campatch\scripts\rel_h\drkscrpt.h: the Dark root
// script class, cScr_RootScript ("RootScript", base EngineRootScript),
// the base of every class gen.osm and the mission modules register. It
// adds the Dark messages, routed to virtual handlers that do nothing.
//
// miss01.osm: constructor 0x10003440, GetClassName 0x10003620,
// DoAddMsgMaps 0x100034F0 (EngineRootScript's, then Damage, Slain,
// ReportMessage, Difficulty), handlers at vtable 0xA4..0xB0, factory
// MakeRootScript 0x1004049E (first class of gen.osm and miss01.osm).
#ifndef DRKSCRPT_H
#define DRKSCRPT_H

#include "damgscrm.h"
#include "diffscrm.h"
#include "engrootscr.h"

class cScr_RootScript : public cScr_EngineRootScript {
public:
    // miss01.osm 0x10003440
    cScr_RootScript(const char *pszName, ObjID iHostObjId) : cScr_EngineRootScript(pszName, iHostObjId) {}

    // miss01.osm 0x10003620
    virtual const char *GetClassName() { return "RootScript"; }

protected:
    virtual void OnDamage_(sDamageScrMsg &msg, cMultiParm *pReply);     // miss01.osm 0x10003470
    virtual void OnSlain_(sSlayMsg &msg, cMultiParm *pReply);           // miss01.osm 0x10003490
    virtual void OnReportMessage_(sReportMsg &msg, cMultiParm *pReply); // miss01.osm 0x100034B0
    virtual void OnDifficulty_(sDiffScrMsg &msg, cMultiParm *pReply);   // miss01.osm 0x100034D0
    virtual void DoAddMsgMaps();

private:
    void RouteDamage(sScrMsg *pMsg, cMultiParm *pReply);        // miss01.osm 0x10003560
    void RouteSlain(sScrMsg *pMsg, cMultiParm *pReply);         // miss01.osm 0x10003590
    void RouteReportMessage(sScrMsg *pMsg, cMultiParm *pReply); // miss01.osm 0x100035C0
    void RouteDifficulty(sScrMsg *pMsg, cMultiParm *pReply);    // miss01.osm 0x100035F0
};

#endif
