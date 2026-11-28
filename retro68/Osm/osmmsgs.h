// Thief PPC: the script messages the OSM root scripts route whose senders
// are not ported yet (tweqs, sounds and schemas, bodies, frobs,
// containers, damage, the report). Each is a bare sScrMsg until its
// sender's module brings the message's fields and persistence; nothing
// sends them yet. The messages of ported senders have their own headers:
// sQuestMsg (quesscpt.h), sSimMsg (simscrm.h), sDiffScrMsg (diffscrm.h),
// sSlayMsg (damgscrm.h).
#ifndef OSMMSGS_H
#define OSMMSGS_H

#include "scrptmsg.h"

struct sTweqMsg : public sScrMsg {};         // "TweqComplete" (Dromed.exe 0x004C4A60)
struct sSoundDoneMsg : public sScrMsg {};    // "SoundDone"
struct sSchemaDoneMsg : public sScrMsg {};   // "SchemaDone"
struct sBodyMsg : public sScrMsg {};         // "Motion*" (Dromed.exe 0x004C89A0)
// "Frob*" (Dromed.exe 0x004BAEB0). Its fields (1.37, from +0x38): where
// the frob came from and went to (eFrobLoc: world 0, inventory 1, tool
// 2), the object frobbed with and the one frobbed, the frobber, how long
// it was held (seconds), aborted. Port: no persistence yet; the only
// sender is the PortDebug "frob" command (the frob system is step 5).
struct sFrobMsg : public sScrMsg {
    enum eFrobLoc { kFrobLocWorld, kFrobLocInv, kFrobLocTool };

    sFrobMsg() : SrcLoc(kFrobLocWorld), DstLoc(kFrobLocWorld), SrcObjId(0), DstObjId(0), Frobber(0),
                 FrobTime(0), Abort(0) {}
    sFrobMsg(ObjID to, const char *pszMessage)
        : sScrMsg(to, pszMessage), SrcLoc(kFrobLocWorld), DstLoc(kFrobLocWorld), SrcObjId(0), DstObjId(0),
          Frobber(0), FrobTime(0), Abort(0) {}

    int SrcLoc;      // +0x38
    int DstLoc;      // +0x3C
    ObjID SrcObjId;  // +0x40
    ObjID DstObjId;  // +0x44
    ObjID Frobber;   // +0x48
    float FrobTime;  // +0x4C
    int Abort;       // +0x50
};
struct sCombineScrMsg : public sScrMsg {};   // "Combine"
struct sContainerScrMsg : public sScrMsg {}; // "Container"
// "Contained" (Dromed.exe 0x004B4480): the container event (2: removed
// from the container) at +0x38, the container +0x3C. Not sent yet.
struct sContainedScrMsg : public sScrMsg {
    int event;        // +0x38
    ObjID container;  // +0x3C
};
struct sDamageScrMsg : public sScrMsg {};    // "Damage" (Dromed.exe 0x004C8E30)
struct sReportMsg : public sScrMsg {};       // "ReportMessage"
// "<stimulus>Stimulus" (the act/react system's, not ported: never sent).
struct sStimMsg : public sScrMsg {};

#endif
