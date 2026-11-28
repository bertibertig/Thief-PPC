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
struct sFrobMsg : public sScrMsg {};         // "Frob*" (Dromed.exe 0x004BAEB0)
struct sCombineScrMsg : public sScrMsg {};   // "Combine"
struct sContainerScrMsg : public sScrMsg {}; // "Container"
struct sContainedScrMsg : public sScrMsg {}; // "Contained" (Dromed.exe 0x004B4480)
struct sDamageScrMsg : public sScrMsg {};    // "Damage" (Dromed.exe 0x004C8E30)
struct sReportMsg : public sScrMsg {};       // "ReportMessage"

#endif
