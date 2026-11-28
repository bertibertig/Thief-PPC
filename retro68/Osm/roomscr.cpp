// Thief PPC: the code of cScr_Room (roomscr.h), as compiled into
// miss01.osm.

#include "roomscr.h"

// The handlers: nothing.
void cScr_Room::OnPlayerRoomEnter_(sRoomMsg &, cMultiParm *) {}
void cScr_Room::OnPlayerRoomExit_(sRoomMsg &, cMultiParm *) {}
void cScr_Room::OnRemotePlayerRoomEnter_(sRoomMsg &, cMultiParm *) {}
void cScr_Room::OnRemotePlayerRoomExit_(sRoomMsg &, cMultiParm *) {}
void cScr_Room::OnCreatureRoomEnter_(sRoomMsg &, cMultiParm *) {}
void cScr_Room::OnCreatureRoomExit_(sRoomMsg &, cMultiParm *) {}
void cScr_Room::OnObjectRoomEnter_(sRoomMsg &, cMultiParm *) {}
void cScr_Room::OnObjectRoomExit_(sRoomMsg &, cMultiParm *) {}
void cScr_Room::OnObjRoomTransit_(sRoomMsg &, cMultiParm *) {}

// miss01.osm 0x10003C60
void cScr_Room::DoAddMsgMaps()
{
    cScr_RootScript::DoAddMsgMaps();
    AddMsgMapEntry("PlayerRoomEnter", SCRIPT_ROUTER(&cScr_Room::RoutePlayerRoomEnter));
    AddMsgMapEntry("PlayerRoomExit", SCRIPT_ROUTER(&cScr_Room::RoutePlayerRoomExit));
    AddMsgMapEntry("RemotePlayerRoomEnter", SCRIPT_ROUTER(&cScr_Room::RouteRemotePlayerRoomEnter));
    AddMsgMapEntry("RemotePlayerRoomExit", SCRIPT_ROUTER(&cScr_Room::RouteRemotePlayerRoomExit));
    AddMsgMapEntry("CreatureRoomEnter", SCRIPT_ROUTER(&cScr_Room::RouteCreatureRoomEnter));
    AddMsgMapEntry("CreatureRoomExit", SCRIPT_ROUTER(&cScr_Room::RouteCreatureRoomExit));
    AddMsgMapEntry("ObjectRoomEnter", SCRIPT_ROUTER(&cScr_Room::RouteObjectRoomEnter));
    AddMsgMapEntry("ObjectRoomExit", SCRIPT_ROUTER(&cScr_Room::RouteObjectRoomExit));
    AddMsgMapEntry("ObjRoomTransit", SCRIPT_ROUTER(&cScr_Room::RouteObjRoomTransit));
}

void cScr_Room::RoutePlayerRoomEnter(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnPlayerRoomEnter_(*static_cast<sRoomMsg *>(pMsg), pReply);
}

void cScr_Room::RoutePlayerRoomExit(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnPlayerRoomExit_(*static_cast<sRoomMsg *>(pMsg), pReply);
}

void cScr_Room::RouteRemotePlayerRoomEnter(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnRemotePlayerRoomEnter_(*static_cast<sRoomMsg *>(pMsg), pReply);
}

void cScr_Room::RouteRemotePlayerRoomExit(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnRemotePlayerRoomExit_(*static_cast<sRoomMsg *>(pMsg), pReply);
}

void cScr_Room::RouteCreatureRoomEnter(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnCreatureRoomEnter_(*static_cast<sRoomMsg *>(pMsg), pReply);
}

void cScr_Room::RouteCreatureRoomExit(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnCreatureRoomExit_(*static_cast<sRoomMsg *>(pMsg), pReply);
}

void cScr_Room::RouteObjectRoomEnter(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnObjectRoomEnter_(*static_cast<sRoomMsg *>(pMsg), pReply);
}

void cScr_Room::RouteObjectRoomExit(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnObjectRoomExit_(*static_cast<sRoomMsg *>(pMsg), pReply);
}

void cScr_Room::RouteObjRoomTransit(sScrMsg *pMsg, cMultiParm *pReply)
{
    OnObjRoomTransit_(*static_cast<sRoomMsg *>(pMsg), pReply);
}
