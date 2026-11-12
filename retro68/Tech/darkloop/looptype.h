// Thief PPC: x:\prj\tech\h\looptype.h: the types of the loop dispatcher
// (darkloop). The game runs as a stack of loop modes; each mode is a list
// of loop clients that receive the loop's messages (frames, mode changes,
// load/save) in priority order. Layouts are those of Dromed.exe 1.37 where
// the code reads them by offset.
#ifndef LOOPTYPE_H
#define LOOPTYPE_H

#include "comtools.h"
#include "aggmemb.h"

struct ILoopClient;
struct ILoopClientFactory;

// A message's argument (a pointer or an int, depending on the message).
struct tLoopMessageData__;
typedef tLoopMessageData__ *tLoopMessageData;
// A client's per-mode initialization data (sLoopModeInitParm).
struct tLoopClientData__;
typedef tLoopClientData__ *tLoopClientData;

typedef ulong tLoopClientCookie;
typedef ulong tLoopMessageSet;
typedef const GUID tLoopClientID;
typedef const GUID tLoopModeID;

typedef int eLoopMessage;
typedef int eLoopMessageResult;
typedef int eLoopModeChangeKind;

// The messages, one bit each (LoopGetMessageName knows all 32).
enum eLoopMessageEnum {
    kMsgNull = 0,
    kMsgStart = 0x01,
    kMsgEnd = 0x02,
    kMsgExit = 0x04,
    kMsgStartBlock = 0x08,
    kMsgBlocked = 0x10,
    kMsgEndBlock = 0x20,
    kMsgBeginFrame = 0x40,       // sLoopFrameInfo *
    kMsgNormalFrame = 0x80,      // sLoopFrameInfo *
    kMsgPauseFrame = 0x100,      // sLoopFrameInfo *
    kMsgEndFrame = 0x200,        // sLoopFrameInfo *
    kMsgEnterMode = 0x1000,      // sLoopTransition *
    kMsgSuspendMode = 0x2000,    // sLoopTransition *
    kMsgResumeMode = 0x4000,     // sLoopTransition *
    kMsgExitMode = 0x8000,       // sLoopTransition *
    kMsgMinorModeChange = 0x10000, // the new minor mode
    kMsgLoad = 0x80000,
    kMsgSave = 0x100000
};

#define kNumLoopMessages 32
#define kMsgsFrame (kMsgBeginFrame | kMsgNormalFrame | kMsgPauseFrame | kMsgEndFrame) // 0x3C0
#define kMsgsMode (kMsgEnterMode | kMsgSuspendMode | kMsgResumeMode | kMsgExitMode)    // 0xF000
#define kMsgsAll 0xFFFFFFFFUL

// ILoopClient::ReceiveMessage results: Halt stops the dispatch.
enum eLoopMessageResultEnum {
    kLoopDispatchContinue = 0,
    kLoopDispatchHalt = 1
};

// SendMessage/PostMessage flags: client order.
enum eLoopMessageDispatchFlagsEnum {
    kDispatchForward = 0x01,
    kDispatchReverse = 0x02
};

// ILoopDispatch::SetDiagnostics flags (debug aids, not reproduced beyond
// storing them).
enum eLoopDiagnosticsEnum {
    kLoopDiagTracking = 0x01,
    kLoopDiagTimings = 0x02,
    kLoopDiagShuffleUnconstrained = 0x04,
    kLoopDiagFrameHeapchk = 0x08,
    kLoopDiagClientHeapchk = 0x10
};

// A client before or after another one, for the messages named.
struct sLoopConstraint {
    sRelativeConstraint constraint;
    tLoopMessageSet messages;
};

// How the loop gets a client from its description.
enum eLoopClientFactoryType {
    kLCF_None,
    kLCF_Singleton, // factory.pClient, AddRef'd
    kLCF_Callback,  // factory.pfnFactory(desc, data)
    kLCF_FactObj    // factory.pFactory->GetClient
};

typedef ILoopClient *(*tLoopClientFactoryFunc)(const struct sLoopClientDesc *, tLoopClientData);

// The callback comes first so static descriptions can name it.
union sLoopClientFactory {
    tLoopClientFactoryFunc pfnFactory;
    ILoopClient *pClient;
    ILoopClientFactory *pFactory;
};

// The original ends in an open array of constraints (from +0x4C) closed
// by kind 0; the port gives it a fixed size.
#define kLoopClientMaxConstraints 16

struct sLoopClientDesc {
    tLoopClientID *pID;           // +0x00
    char szName[40];              // +0x04
    int priority;                 // +0x2C
    tLoopMessageSet interests;    // +0x30
    int factoryType;              // +0x34 eLoopClientFactoryType
    sLoopClientFactory factory;   // +0x38
    ulong clientData[4];          // +0x3C
    sLoopConstraint dispatchConstraints[kLoopClientMaxConstraints]; // +0x4C
};

// A mode's per-client initialization data; a list ends with pID NULL.
struct sLoopModeInitParm {
    tLoopClientID *pID;
    tLoopClientData data;
};
typedef sLoopModeInitParm *sLoopModeInitParmList;

// What ILoop::Go and ChangeMode start.
struct sLoopInstantiator {
    tLoopModeID *pID;
    int minorMode;
    sLoopModeInitParmList init;
};

struct sLoopModeName {
    tLoopModeID *pID;
    char szName[32];
};

struct sLoopModeDesc {
    sLoopModeName name;
    tLoopClientID **ppClientIDs; // +0x24
    uint nClients;               // +0x28
};

enum eLoopModeChangeKindEnum {
    kLoopModePush,
    kLoopModeSwitch,
    kLoopModeUnwindTo
};

struct sLoopFrameInfo {
    int fMinorMode;
    uint nCount;
    ulong nTicks; // timer at the start of the frame
    ulong dTicks; // time since the last frame
};

struct sLoopTransition {
    sLoopInstantiator from;
    sLoopInstantiator to;
};

#endif
