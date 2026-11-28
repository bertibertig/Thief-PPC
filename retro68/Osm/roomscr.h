// Thief PPC: r:\prj\campatch\scripts\rel_h\rooscrpt.h's script class
// cScr_Room ("Room", base RootScript; gen.osm's third class): the base of
// the room scripts. It routes the room messages (Dark/rooscrpt.h, sent by
// Dark/rooms.cpp) to virtual handlers that do nothing.
//
// miss01.osm: constructor 0x10003B10, GetClassName 0x10003ED0,
// DoAddMsgMaps 0x10003C60 (RootScript's, then the messages in the order
// of the handlers), handlers at vtable 0xB4..0xD4 (0x10003B40 ...
// 0x10003C40, 0x20 apart), factory 0x10040628. (Port: the file is not
// called rooscrpt.h, which is the engine's message header.)
#ifndef ROOMSCR_H
#define ROOMSCR_H

#include "drkscrpt.h"
#include "rooscrpt.h"

class cScr_Room : public cScr_RootScript {
public:
    // miss01.osm 0x10003B10
    cScr_Room(const char *pszName, ObjID iHostObjId) : cScr_RootScript(pszName, iHostObjId) {}

    // miss01.osm 0x10003ED0
    virtual const char *GetClassName() { return "Room"; }

protected:
    virtual void OnPlayerRoomEnter_(sRoomMsg &msg, cMultiParm *pReply);       // miss01.osm 0x10003B40
    virtual void OnPlayerRoomExit_(sRoomMsg &msg, cMultiParm *pReply);        // miss01.osm 0x10003B60
    virtual void OnRemotePlayerRoomEnter_(sRoomMsg &msg, cMultiParm *pReply); // miss01.osm 0x10003B80
    virtual void OnRemotePlayerRoomExit_(sRoomMsg &msg, cMultiParm *pReply);  // miss01.osm 0x10003BA0
    virtual void OnCreatureRoomEnter_(sRoomMsg &msg, cMultiParm *pReply);     // miss01.osm 0x10003BC0
    virtual void OnCreatureRoomExit_(sRoomMsg &msg, cMultiParm *pReply);      // miss01.osm 0x10003BE0
    virtual void OnObjectRoomEnter_(sRoomMsg &msg, cMultiParm *pReply);       // miss01.osm 0x10003C00
    virtual void OnObjectRoomExit_(sRoomMsg &msg, cMultiParm *pReply);        // miss01.osm 0x10003C20
    virtual void OnObjRoomTransit_(sRoomMsg &msg, cMultiParm *pReply);        // miss01.osm 0x10003C40
    virtual void DoAddMsgMaps();

private:
    void RoutePlayerRoomEnter(sScrMsg *pMsg, cMultiParm *pReply);
    void RoutePlayerRoomExit(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteRemotePlayerRoomEnter(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteRemotePlayerRoomExit(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteCreatureRoomEnter(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteCreatureRoomExit(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteObjectRoomEnter(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteObjectRoomExit(sScrMsg *pMsg, cMultiParm *pReply);
    void RouteObjRoomTransit(sScrMsg *pMsg, cMultiParm *pReply);
};

#endif
