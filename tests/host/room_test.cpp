// Thief PPC host test: the room database (Dark/room.cpp, rportal.cpp,
// rooms.cpp, roomutil.cpp, rooscrpt.cpp) on the training mission's
// ROOM_DB block, against the facts read from Dromed.exe 1.37 and
// miss1.mis (re/formats/roomdb.md): 87 rooms with 270 portals, the block
// consumed exactly, a write that gives the same bytes, every room
// containing its center, the start room, the moves between neighbouring
// rooms with their room messages (exit, enter, transit; none between
// rooms of one room object), a jump that loses the object without an
// exit message and finds it again without an enter message, and the
// watch list following the object. The script messages go to a logging
// stand-in of the script manager.
//
//   tools/host_run.sh --build-only
//   O=.host-out/obj
//   g++ -m32 -g -std=gnu++98 -iquote retro68/Dark -iquote retro68/Tech/comtools \
//       -iquote retro68/Tech/cpptools -iquote retro68/Tech/lg -iquote retro68/Tech/appcore \
//       -iquote retro68/Tech/script -iquote retro68/Tech/darkloop -iquote retro68/Tech/tagfile \
//       -iquote retro68/Platform -idirafter retro68/Platform/win32-include tests/host/room_test.cpp \
//       $O/Dark_room.cpp.o $O/Dark_rooms.cpp.o $O/Dark_rportal.cpp.o $O/Dark_roomutil.cpp.o \
//       $O/Dark_rooscrpt.cpp.o $O/Tech_script_multparm.cpp.o $O/Tech_script_persist.cpp.o \
//       $O/Tech_script_scrptmsg.cpp.o $O/Tech_comtools_*.o $O/Tech_cpptools_*.o \
//       $O/Tech_lg_appagg.cpp.o $O/Tech_lg_hashfns.cpp.o $O/Tech_lg_lglog.cpp.o \
//       $O/Tech_appcore_appcore.cpp.o $O/Platform_msvc_qsort.c.o -o room_test
//   ./room_test "$THIEF_INSTALL_DIR/miss1.mis"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "aggmemb.h"
#include "appagg.h"
#include "appcore.h"
#include "playrobj.h"
#include "room.h"
#include "rooms.h"
#include "rooscrpt.h"
#include "roomutil.h"
#include "rportal.h"
#include "scrptapi.h"
#include "thief_platform.h"
#include "UnportedSim.h"
#include "app_stubs.h"
#include "script_stubs.h"

DEFINE_LG_GUID(IID_IScriptMan, 0xCF);

extern "C" void ThiefLog(const char *, ...) {}
extern "C" void ThiefLogAlways(const char *, ...) {}

static int s_nFailures;
static int s_nCritical;
static std::string s_Log;

extern "C" void CriticalMsg(const char *text, const char *, int)
{
    ++s_nCritical;
    printf("  CriticalMsg: %s\n", text);
}

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
            ++s_nFailures;                                                   \
        }                                                                    \
    } while (0)

static void Log(const char *format, ...)
{
    char buffer[256];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    if (!s_Log.empty())
        s_Log += ' ';
    s_Log += buffer;
}

static int Expect(const std::string &expected)
{
    int ok = s_Log == expected;

    if (!ok)
        printf("  log:      %s\n  expected: %s\n", s_Log.c_str(), expected.c_str());
    s_Log.clear();
    return ok;
}

// Stand-ins of the modules that are not part of this test.
ObjID gPlayerObj;
cRooms *g_pRooms;
BOOL StandInObjIsAI(ObjID)
{
    return FALSE;
}

// Logs each message as name:to(from>to,move,type,transition).
class cLogScriptMan : public cTestScriptMan {
public:
    virtual HRESULT SendMessage(sScrMsg *msg, sMultiParm *)
    {
        const sRoomMsg *room = (const sRoomMsg *)msg;

        Log("%s:%d(%d>%d,%d,%d,%d)", msg->message, msg->to, room->FromObjId, room->ToObjId, room->MoveObjId,
            room->ObjType, room->TransitionType);
        return S_OK;
    }
};

static cLogScriptMan s_ScriptMan;

// The block in memory: a read moves bytes out and converts to the host's
// order, a write converts and appends (as roomloop.cpp's RoomMove).
static const unsigned char *s_pRead;
static size_t s_nReadPos;
static size_t s_nReadSize;
static std::string s_Written;
static int s_bWriting;

static void SwapIn(void *buf, size_t elsize, size_t nelem)
{
    unsigned char *p = (unsigned char *)buf;
    size_t i;

    for (i = 0; i < nelem; ++i, p += elsize) {
        if (elsize == 4)
            *(unsigned *)p = ThiefReadLE32(p);
        else if (elsize == 2)
            *(unsigned short *)p = ThiefReadLE16(p);
    }
}

static void SwapOut(void *buf, size_t elsize, size_t nelem)
{
    unsigned char *p = (unsigned char *)buf;
    size_t i;

    for (i = 0; i < nelem; ++i, p += elsize) {
        if (elsize == 4)
            ThiefWriteLE32(p, *(unsigned *)p);
        else if (elsize == 2)
            ThiefWriteLE16(p, *(unsigned short *)p);
    }
}

static void MemMove(void *buf, size_t elsize, size_t nelem)
{
    size_t n = elsize * nelem;

    if (s_bWriting) {
        SwapOut(buf, elsize, nelem);
        s_Written.append((const char *)buf, n);
        SwapIn(buf, elsize, nelem);
        return;
    }
    if (s_nReadPos + n > s_nReadSize) {
        printf("  read past the block's end\n");
        ++s_nFailures;
        memset(buf, 0, n);
        s_nReadPos = s_nReadSize;
        return;
    }
    memcpy(buf, s_pRead + s_nReadPos, n);
    s_nReadPos += n;
    SwapIn(buf, elsize, nelem);
}

// The ROOM_DB block's data (after the tag file's 24-byte block header),
// found through the file's table of contents.
static int FindRoomDB(const std::vector<unsigned char> &file, size_t *offset, size_t *size)
{
    unsigned toc;
    unsigned n;
    unsigned i;

    if (file.size() < 4)
        return FALSE;
    toc = ThiefReadLE32(&file[0]);
    if (toc + 4 > file.size())
        return FALSE;
    n = ThiefReadLE32(&file[toc]);
    for (i = 0; i < n; ++i) {
        const unsigned char *entry = &file[toc + 4 + i * 20];

        if (strncmp((const char *)entry, "ROOM_DB", 12) == 0) {
            *offset = ThiefReadLE32(entry + 12) + 24;
            *size = ThiefReadLE32(entry + 16);
            return TRUE;
        }
    }
    return FALSE;
}

static mxs_vector Vec(float x, float y, float z)
{
    mxs_vector v;

    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}

static std::string Msgs(const char *exitName, const char *enterName, cRoom *from, cRoom *to, ObjID obj, int type)
{
    char buffer[256];

    snprintf(buffer, sizeof(buffer), "%s:%d(%d>%d,%d,%d,1) %s:%d(%d>%d,%d,%d,0) ObjRoomTransit:%d(%d>%d,%d,%d,2)",
             exitName, from->GetObjID(), from->GetObjID(), to->GetObjID(), obj, type, enterName, to->GetObjID(),
             from->GetObjID(), to->GetObjID(), obj, type, obj, from->GetObjID(), to->GetObjID(), obj, type);
    return buffer;
}

static int InWatch(cRoom *room, ObjID obj)
{
    int i;

    for (i = 0; i < room->GetWatchSize(kAllObjWatchHandle); ++i) {
        if (room->GetWatchElem(kAllObjWatchHandle, i) == obj)
            return TRUE;
    }
    return FALSE;
}

// Every portal from a room to a room of another object: the object goes
// from the near room's center to the far room's; then the same for the
// player; then the first portal between two rooms of one object.
static void TestMoves(void)
{
    const ObjID obj = 500;
    int moves = 0;
    int silent = 0;
    int r;
    int i;

    for (r = 0; r < g_pRooms->GetNumRooms(); ++r) {
        cRoom *from = g_pRooms->GetRoom(r);

        for (i = 0; i < from->GetNumPortals(); ++i) {
            cRoom *to = from->GetPortalFarRoom(i);

            if (g_pRooms->RoomFromPoint(from->GetCenterPt()) != from ||
                g_pRooms->RoomFromPoint(to->GetCenterPt()) != to)
                continue;
            g_pRooms->SetObjRoom(obj, NULL);
            CHECK(g_pRooms->FindObjRoom(obj, from->GetCenterPt()));
            CHECK(g_pRooms->GetObjRoom(obj) == from);
            CHECK(InWatch(from, obj));
            CHECK(Expect(""));
            g_pRooms->UpdateRoomData(obj, to->GetCenterPt());
            CHECK(g_pRooms->GetObjRoom(obj) == to);
            CHECK(!InWatch(from, obj));
            CHECK(InWatch(to, obj));
            if (from->GetObjID() != to->GetObjID()) {
                CHECK(Expect(Msgs("ObjectRoomExit", "ObjectRoomEnter", from, to, obj, sRoomMsg::kObject)));
                ++moves;
            } else {
                CHECK(Expect(""));
                ++silent;
            }
        }
    }
    printf("  %d moves between room objects, %d within one\n", moves, silent);
    CHECK(moves > 0);
    CHECK(silent > 0);

    // The player.
    for (r = 0; r < g_pRooms->GetNumRooms(); ++r) {
        cRoom *from = g_pRooms->GetRoom(r);
        cRoom *to;

        if (from->GetNumPortals() == 0)
            continue;
        to = from->GetPortalFarRoom(0);
        if (to->GetObjID() == from->GetObjID() || g_pRooms->RoomFromPoint(from->GetCenterPt()) != from ||
            g_pRooms->RoomFromPoint(to->GetCenterPt()) != to)
            continue;
        gPlayerObj = 1;
        g_pRooms->FindObjRoom(gPlayerObj, from->GetCenterPt());
        g_pRooms->UpdateRoomData(gPlayerObj, to->GetCenterPt());
        CHECK(Expect(Msgs("PlayerRoomExit", "PlayerRoomEnter", from, to, gPlayerObj, sRoomMsg::kPlayer)));
        g_pRooms->SetObjRoom(gPlayerObj, NULL);
        gPlayerObj = 0;
        break;
    }
    g_pRooms->SetObjRoom(obj, NULL);
}

// A jump to a room that is neither a neighbour nor a neighbour's
// neighbour: the object is in no room (no exit message); the next update
// finds the room (no enter message).
static void TestJump(void)
{
    const ObjID obj = 501;
    cRoom *from = g_pRooms->RoomFromPoint(Vec(28.5f, 6.5f, 5.6f));
    cRoom *to = g_pRooms->RoomFromPoint(Vec(-140.0f, 220.0f, 5.6f));

    CHECK(from != NULL && to != NULL && from != to);
    if (from == NULL || to == NULL)
        return;
    g_pRooms->FindObjRoom(obj, Vec(28.5f, 6.5f, 5.6f));
    g_pRooms->UpdateRoomData(obj, Vec(-140.0f, 220.0f, 5.6f));
    CHECK(g_pRooms->GetObjRoom(obj) == NULL);
    CHECK(!InWatch(from, obj));
    g_pRooms->UpdateRoomData(obj, Vec(-140.0f, 220.0f, 5.6f));
    CHECK(g_pRooms->GetObjRoom(obj) == to);
    CHECK(InWatch(to, obj));
    CHECK(Expect(""));
    // Outside every room.
    g_pRooms->UpdateRoomData(obj, Vec(10000.0f, 10000.0f, 10000.0f));
    CHECK(g_pRooms->GetObjRoom(obj) == NULL);
    CHECK(!InWatch(to, obj));
    CHECK(Expect(""));
}

static void TestBlock(const unsigned char *data, size_t size)
{
    BOOL ok = FALSE;
    int portals = 0;
    int maxPortals = 0;
    int i;
    cRoom *start;

    s_pRead = data;
    s_nReadSize = size;
    s_nReadPos = 0;
    s_bWriting = FALSE;
    MemMove(&ok, 4, 1);
    CHECK(ok == 1);
    g_pRooms->Read(MemMove);
    CHECK(s_nReadPos == size);
    CHECK(g_pRooms->GetNumRooms() == 87);
    for (i = 0; i < g_pRooms->GetNumPortals(); ++i) {
        if (g_pRooms->GetPortal(i) != NULL)
            ++portals;
    }
    for (i = 0; i < g_pRooms->GetNumRooms(); ++i) {
        cRoom *room = g_pRooms->GetRoom(i);

        if (room->GetNumPortals() > maxPortals)
            maxPortals = room->GetNumPortals();
        CHECK(room->GetRoomID() == i);
        CHECK(room->GetNumWatchLists() == 2);
        CHECK(room->PointInside(room->GetCenterPt()));
    }
    printf("  %d rooms, %d portals (%d slots), at most %d per room, %u of %u bytes\n", g_pRooms->GetNumRooms(),
           portals, g_pRooms->GetNumPortals(), maxPortals, (unsigned)s_nReadPos, (unsigned)size);
    CHECK(portals == 270);
    CHECK(maxPortals == 9);

    // The write gives the block's bytes back.
    s_Written.clear();
    s_bWriting = TRUE;
    MemMove(&ok, 4, 1);
    g_pRooms->Write(MemMove);
    s_bWriting = FALSE;
    CHECK(s_Written.size() == size);
    CHECK(s_Written.size() == size && memcmp(s_Written.data(), data, size) == 0);

    // The player's start (tests/locations/miss1.txt start_room): room 56,
    // the object the room scripts call "Library" (64).
    start = g_pRooms->RoomFromPoint(Vec(28.5f, 6.5f, 5.6f));
    CHECK(start != NULL && start->GetRoomID() == 56 && start->GetObjID() == 64);
    CHECK(g_pRooms->RoomFromPoint(Vec(10000.0f, 10000.0f, 10000.0f)) == NULL);
}

int main(int argc, char **argv)
{
    IAggregate *aggregate;
    std::vector<unsigned char> file;
    size_t offset = 0;
    size_t size = 0;
    FILE *f;
    long length;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 2) {
        printf("usage: room_test miss1.mis\n");
        return 2;
    }
    f = fopen(argv[1], "rb");
    if (f == NULL) {
        printf("cannot open %s\n", argv[1]);
        return 2;
    }
    fseek(f, 0, SEEK_END);
    length = ftell(f);
    fseek(f, 0, SEEK_SET);
    file.resize((size_t)length);
    if (fread(&file[0], 1, file.size(), f) != file.size())
        file.clear();
    fclose(f);
    if (!FindRoomDB(file, &offset, &size) || offset + size > file.size()) {
        printf("no ROOM_DB in %s\n", argv[1]);
        return 2;
    }

    CHECK(AppAggregateCreate(&IID_IAggregate) == S_OK);
    aggregate = AppGetObj(IAggregate);
    TestScriptManCreate(aggregate, &s_ScriptMan);
    aggregate->Init();
    aggregate->Release();

    g_pRooms = new cRooms;
    CHECK(g_pRooms->GetNumWatches() == 1);
    TestBlock(&file[offset], size);
    TestMoves();
    TestJump();
    g_pRooms->ClearRooms();
    CHECK(g_pRooms->GetNumRooms() == 0 && g_pRooms->GetNumPortals() == 0);
    delete g_pRooms;
    g_pRooms = NULL;

    printf("%s: %d failure(s), %d CriticalMsg(s)\n", s_nFailures == 0 ? "PASS" : "FAIL", s_nFailures, s_nCritical);
    AppOnExit();
    return s_nFailures != 0;
}
