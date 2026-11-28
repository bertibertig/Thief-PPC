// Thief PPC: src\physics\phmsg.cpp (Dromed.exe module phmsg.obj) and the
// physics' cSubscribeService (framewrk subscrip.obj): the physics'
// messages to the scripts, sent at once (IScriptMan::SendMessage) to the
// subscribed objects (phmsg.h). The code listeners (g_pPhysListeners,
// PhysListen) and the networking checks are left out; a script's Slay or
// NonPhys reply is logged, not carried out (the damage model's SlayObject
// and PhysDeregisterModel come with the weapons, step 5).

#include "phmsg.h"

#include <string.h>

#include "appagg.h"
#include "phscrpt.h"
#include "scrptapi.h"
#include "thief_platform.h"

// cSubscription (0x20 bytes: the hash link, the object, 14 counters); the
// port keeps a plain array, there are a handful of subscribed objects.
#define MAX_NUM_BITS 14
#define MAX_SUBSCRIPTIONS 128

struct sSubscription {
    ObjID obj;
    short bitCount[MAX_NUM_BITS];
};

static sSubscription s_aSubscriptions[MAX_SUBSCRIPTIONS];
static int s_nSubscriptions;
// m_numBits: PhysInit makes the service with 3 (Dromed.exe 0x0052967C);
// Read takes the file's.
static int s_nNumBits = 3;

static sSubscription *FindSubscription(ObjID obj)
{
    int i;

    for (i = 0; i < s_nSubscriptions; ++i) {
        if (s_aSubscriptions[i].obj == obj)
            return &s_aSubscriptions[i];
    }
    return NULL;
}

// Dromed.exe 0x00455580 (cSubscribeService::Subscribe): each of the first
// m_numBits bits counts once more; the node is made on the first.
void PhysSubscribe(ObjID obj, int bits)
{
    sSubscription *sub = FindSubscription(obj);
    int i;

    if (sub == NULL) {
        if (s_nSubscriptions == MAX_SUBSCRIPTIONS) {
            ThiefLogAlways("physics: more than %d subscribed objects, obj %ld left out", MAX_SUBSCRIPTIONS,
                           (long)obj);
            return;
        }
        sub = &s_aSubscriptions[s_nSubscriptions++];
        memset(sub, 0, sizeof(*sub));
        sub->obj = obj;
    }
    for (i = 0; i < s_nNumBits; ++i) {
        if (bits & (1 << i))
            ++sub->bitCount[i];
    }
}

// Dromed.exe 0x00455670 (cSubscribeService::Unsubscribe): the node goes
// when none of its counters is left.
void PhysUnsubscribe(ObjID obj, int bits)
{
    sSubscription *sub = FindSubscription(obj);
    int i, empty = TRUE;

    if (sub == NULL) {
        ThiefLog("physics: attempt to unsubscribe non-subscribed obj %ld", (long)obj);
        return;
    }
    for (i = 0; i < s_nNumBits; ++i) {
        if ((bits & (1 << i)) && sub->bitCount[i] > 0)
            --sub->bitCount[i];
        if (sub->bitCount[i] > 0)
            empty = FALSE;
    }
    if (empty)
        *sub = s_aSubscriptions[--s_nSubscriptions];
}

// Dromed.exe 0x004557F0 (cSubscribeService::IsSubscribed): the object has
// a node and each asked bit among the first m_numBits counts.
int PhysIsSubscribed(ObjID obj, int bits)
{
    sSubscription *sub;
    int i;

    if (s_nSubscriptions == 0)
        return FALSE;
    sub = FindSubscription(obj);
    if (sub == NULL)
        return FALSE;
    for (i = 0; i < s_nNumBits; ++i) {
        if ((bits & (1 << i)) && sub->bitCount[i] == 0)
            return FALSE;
    }
    return TRUE;
}

// Dromed.exe 0x00455570 (cSubscribeService::Reset)
void PhysSubscriptionsReset(void)
{
    s_nSubscriptions = 0;
}

int PhysNumSubscriptions(void)
{
    return s_nSubscriptions;
}

// Dromed.exe 0x004558A0 (cSubscribeService::Read): int m_numBits, int
// count, per node the object and 14 shorts.
void PhysSubscriptionsRead(PhysMsgReadFunc read)
{
    uchar b[4 + 2 * MAX_NUM_BITS];
    int count, i, k;

    PhysSubscriptionsReset();
    read(b, 4, 1);
    s_nNumBits = (int)ThiefReadLE32(b);
    if (s_nNumBits < 0 || s_nNumBits > MAX_NUM_BITS)
        s_nNumBits = 3;
    read(b, 4, 1);
    count = (int)ThiefReadLE32(b);
    for (i = 0; i < count; ++i) {
        sSubscription *sub;

        read(b, 1, sizeof(b));
        if (s_nSubscriptions == MAX_SUBSCRIPTIONS)
            continue;
        sub = &s_aSubscriptions[s_nSubscriptions++];
        sub->obj = (ObjID)(int)ThiefReadLE32(b);
        for (k = 0; k < MAX_NUM_BITS; ++k)
            sub->bitCount[k] = (short)ThiefReadLE16(b + 4 + 2 * k);
    }
}

// Port: the first messages are logged (the autotests' proof).
#define MAX_LOGGED_MSGS 16
static int s_nLoggedMsgs;

static void Send(sPhysMsg *msg, int *reply)
{
    IScriptMan *scriptMan = AppGetObj(IScriptMan);
    cMultiParm result = kPM_StatusQuo;

    if (scriptMan == NULL)
        return;
    scriptMan->SendMessage(msg, &result);
    SafeRelease(scriptMan);
    if (reply != NULL)
        *reply = (int)result;
    if (s_nLoggedMsgs < MAX_LOGGED_MSGS) {
        ++s_nLoggedMsgs;
        ThiefLog("physics: %s to obj %ld (reply %d)%s", (const char *)msg->message, (long)msg->to, (int)result,
                 s_nLoggedMsgs == MAX_LOGGED_MSGS ? ", no more logged" : "");
    }
}

// Dromed.exe 0x0051ECB0
void PhysMessageFellAsleep(ObjID obj)
{
    if (!PhysIsSubscribed(obj, kFellAsleepMsg))
        return;
    sPhysMsg msg(obj, kFellAsleepMsg);
    Send(&msg, NULL);
}

// Dromed.exe 0x0051EDD0
void PhysMessageWokeUp(ObjID obj)
{
    if (!PhysIsSubscribed(obj, kWokeUpMsg))
        return;
    sPhysMsg msg(obj, kWokeUpMsg);
    Send(&msg, NULL);
}

// Dromed.exe 0x0051EEF0: to every object, subscribed or not.
void PhysMessageMadePhysical(ObjID obj)
{
    sPhysMsg msg(obj, kMadePhysMsg);
    Send(&msg, NULL);
}

// Dromed.exe 0x0051F000
void PhysMessageMadeNonPhysical(ObjID obj)
{
    sPhysMsg msg(obj, kMadeNonPhysMsg);
    Send(&msg, NULL);
}

static void LogReply(const char *what, ObjID obj, int reply)
{
    if (reply == kPM_Slay || reply == kPM_NonPhys)
        ThiefLog("physics: obj %ld %s reply %s not ported", (long)obj, what, reply == kPM_Slay ? "Slay" : "NonPhys");
}

// Dromed.exe 0x0051F110 (PhysMessageCollision): to the first object, and
// for an object collision to the second with the normal reversed and the
// first as its collision object (the submodel stays the first's, as in
// 1.37).
void PhysMessageCollision(ObjID obj, int submod, int type, ObjID collObj, int collSubmod, const mxs_vector &normal,
                          float magnitude, const mxs_vector &pt, int *reply1, int *reply2)
{
    int sub1, sub2;

    *reply1 = *reply2 = kPM_StatusQuo;
    sub1 = PhysIsSubscribed(obj, kCollisionMsg);
    sub2 = type == kCollObject && PhysIsSubscribed(collObj, kCollisionMsg);
    if (!sub1 && !sub2)
        return;
    if (sub1) {
        sPhysMsg msg(obj, submod, type, collObj, collSubmod, normal, magnitude, pt);
        Send(&msg, reply1);
        LogReply("PhysCollision", obj, *reply1);
    }
    if (sub2) {
        mxs_vector reversed = { -normal.x, -normal.y, -normal.z };
        sPhysMsg msg(collObj, submod, type, obj, collSubmod, reversed, magnitude, pt);
        Send(&msg, reply2);
        LogReply("PhysCollision", collObj, *reply2);
    }
}

// Dromed.exe 0x0051F700
void PhysMessageContactCreate(ObjID obj, int submod, int type, ObjID contactObj, int contactSubmod)
{
    int reply = kPM_StatusQuo;

    if (!PhysIsSubscribed(obj, kContactMsg))
        return;
    sPhysMsg msg(obj, submod, kContactCreate, type, contactObj, contactSubmod);
    Send(&msg, &reply);
    LogReply("PhysContactCreate", obj, reply);
}

// Dromed.exe 0x0051F960
void PhysMessageContactDestroy(ObjID obj, int submod, int type, ObjID contactObj, int contactSubmod)
{
    int reply = kPM_StatusQuo;

    if (!PhysIsSubscribed(obj, kContactMsg))
        return;
    sPhysMsg msg(obj, submod, kContactDestroy, type, contactObj, contactSubmod);
    Send(&msg, &reply);
    LogReply("PhysContactDestroy", obj, reply);
}

// Dromed.exe 0x0051FBC0
void PhysMessageEnter(ObjID obj, ObjID transObj, int transSubmod)
{
    if (!PhysIsSubscribed(obj, kEnterExitMsg))
        return;
    sPhysMsg msg(obj, kEnter, transObj, transSubmod);
    Send(&msg, NULL);
}

// Dromed.exe 0x0051FD30
void PhysMessageExit(ObjID obj, ObjID transObj, int transSubmod)
{
    if (!PhysIsSubscribed(obj, kEnterExitMsg))
        return;
    sPhysMsg msg(obj, kExit, transObj, transSubmod);
    Send(&msg, NULL);
}
